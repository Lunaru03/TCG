import json
import os
import random
import time
from dotenv import load_dotenv
from pymongo import MongoClient
from pymongo.errors import BulkWriteError, OperationFailure, PyMongoError

load_dotenv()

SEMILLA = 2026
TOTAL_SINTETICAS = 600


def conectar_admin():
    user = os.getenv("MONGO_ADMIN_USER", "tcg_admin")
    pwd = os.getenv("MONGO_ADMIN_PASS", "AdminTcg2026!")
    host = os.getenv("MONGO_HOST", "localhost")
    port = os.getenv("MONGO_PORT", "27017")
    db_name = os.getenv("MONGO_DB", "tcg_db")
    uri = f"mongodb://{user}:{pwd}@{host}:{port}/{db_name}?authSource={db_name}"
    client = MongoClient(uri, serverSelectionTimeoutMS=5000)
    client.admin.command("ping")
    return client, client[db_name]


def expandir_mazo(mazo_doc):
    lista = []
    for item in mazo_doc["composicion"]:
        lista.extend([int(item["carta_id"])] * int(item["cantidad"]))
    return lista


def es_reaccion(carta):
    tipo = carta["tipo"]
    datos = carta["datos"]
    if tipo == "CRIATURA":
        return "FLASH" in datos.get("keywords", [])
    if tipo in ("HECHIZO_OFENSIVO", "HECHIZO_UTILIDAD"):
        return bool(datos.get("es_instantaneo", False))
    if tipo == "ARTEFACTO":
        return bool(datos.get("flash", False))
    return False


def es_soporte_back(carta):
    if carta["tipo"] != "CRIATURA":
        return False
    datos = carta["datos"]
    return ("pasiva" in datos) or ("activa" in datos)


def simular_partida(catalogo, mazos_ids, mazo_j1, mazo_j2, ts_base, rng):
    hp = {1: 20, 2: 20}
    mana_max = {1: 2, 2: 2}
    barajas = {1: list(mazos_ids[mazo_j1]), 2: list(mazos_ids[mazo_j2])}
    rng.shuffle(barajas[1])
    rng.shuffle(barajas[2])

    manos = {1: [barajas[1].pop() for _ in range(5)], 2: [barajas[2].pop() for _ in range(5)]}
    tablero = {1: {}, 2: {}}  #{(fila, col): {"id": int, "atk": int, "hp": int, "esc": int}}
    artefactos = {1: [], 2: []}

    eventos = []
    seq = 0

    def push_ev(turno, jid, tipo, causa, orig, obj, fila, col, valor):
        nonlocal seq
        seq += 1
        eventos.append({
            "seq": seq,
            "turno": int(turno),
            "jugador_id": int(jid),
            "tipo": tipo,
            "causa": causa,
            "carta_origen_id": int(orig),
            "carta_objetivo_id": int(obj),
            "fila": int(fila),
            "col": int(col),
            "valor": int(max(0, valor)),
        })

    def casilla_libre(jid, prefiere_back):
        filas = [1, 0] if prefiere_back else [0, 1]
        for f in filas:
            cols = [0, 1, 2, 3]
            rng.shuffle(cols)
            for c in cols:
                if (f, c) not in tablero[jid]:
                    return f, c
        return None

    iniciador = rng.choice([1, 2])
    turno = 0

    while hp[1] > 0 and hp[2] > 0 and turno < 24:
        turno += 1
        activo = iniciador if (turno % 2 == 1) else (3 - iniciador)
        rival = 3 - activo

        mana = mana_max[activo]
        if mana_max[activo] < 10:
            mana_max[activo] += 1

        #Robo de inicio de turno
        if barajas[activo]:
            robada = barajas[activo].pop()
            manos[activo].append(robada)
            push_ev(turno, activo, "ROBAR_CARTAS", "REGLA", 0, robada, -1, -1, 1)

        #Pasivas de artefactos y retaguardia
        for art_id in artefactos[activo]:
            pas = catalogo[art_id]["datos"].get("pasiva")
            if not pas:
                continue
            ef = pas["efecto"]
            val = pas["valor"]
            if ef == "curar_jugador":
                hp[activo] = min(24, hp[activo] + val)
            elif ef == "ganar_mana":
                mana += val
            elif ef == "robar_cartas" and barajas[activo]:
                c_rob = barajas[activo].pop()
                manos[activo].append(c_rob)
                push_ev(turno, activo, "ROBAR_CARTAS", "PASIVA", art_id, 0, -1, -1, 1)

        for (f, c), unit in list(tablero[activo].items()):
            if f != 1:
                continue
            pas = catalogo[unit["id"]]["datos"].get("pasiva")
            if not pas:
                continue
            if pas["efecto"] == "ganar_mana":
                mana += pas["valor"]
            elif pas["efecto"] == "curar_jugador":
                hp[activo] = min(24, hp[activo] + pas["valor"])
            elif pas["efecto"] == "pasiva_buff_frente" and (0, c) in tablero[activo]:
                tablero[activo][(0, c)]["atk"] += pas["valor"]
            elif pas["efecto"] == "pasiva_escudo_frente" and (0, c) in tablero[activo]:
                tablero[activo][(0, c)]["esc"] += pas["valor"]

        #Fase principal: jugar hasta 2 cartas con el mana disponible
        jugadas = 0
        rng.shuffle(manos[activo])
        for cid in list(manos[activo]):
            if jugadas >= 2 or hp[1] <= 0 or hp[2] <= 0:
                break
            carta = catalogo[cid]
            costo = carta["costo"]
            if costo > mana:
                continue

            tipo = carta["tipo"]
            datos = carta["datos"]

            if tipo == "CRIATURA":
                pos = casilla_libre(activo, es_soporte_back(carta))
                if not pos:
                    continue
                f, c = pos
                mana -= costo
                manos[activo].remove(cid)
                jugadas += 1

                etb = datos.get("ETB")
                obj_id = 0
                if etb and etb["objetivo"] == "CRIATURA_ENEMIGA" and tablero[rival]:
                    k_obj = rng.choice(list(tablero[rival].keys()))
                    obj_id = tablero[rival][k_obj]["id"]

                push_ev(turno, activo, "JUGAR_CARTA", "ACCION_TURNO", cid, obj_id, f, c, costo)
                tablero[activo][(f, c)] = {
                    "id": cid,
                    "atk": datos["ataque_base"],
                    "hp": datos["vida_base"],
                    "esc": datos["generacion_escudo_base"],
                }

                #Efecto ETB de criatura
                if etb:
                    ef = etb["efecto"]
                    val = etb["valor"]
                    if ef == "robar_cartas" and barajas[activo]:
                        manos[activo].append(barajas[activo].pop())
                        push_ev(turno, activo, "ROBAR_CARTAS", "ETB", cid, 0, -1, -1, 1)
                    elif ef == "dano_criatura" and tablero[rival]:
                        k_obj = rng.choice(list(tablero[rival].keys()))
                        u_obj = tablero[rival][k_obj]
                        d = max(0, val - u_obj["esc"])
                        u_obj["esc"] = max(0, u_obj["esc"] - val)
                        if d > 0:
                            u_obj["hp"] -= d
                            push_ev(turno, activo, "DANO_CRIATURA", "ETB", cid, u_obj["id"], k_obj[0], k_obj[1], d)
                            if u_obj["hp"] <= 0:
                                push_ev(turno, rival, "MUERTE_CRIATURA", "ETB", cid, u_obj["id"], k_obj[0], k_obj[1], 0)
                                del tablero[rival][k_obj]
                    elif ef == "dano_front_enemigo":
                        for k_obj in [k for k in list(tablero[rival].keys()) if k[0] == 0]:
                            u_obj = tablero[rival][k_obj]
                            d = max(0, val - u_obj["esc"])
                            u_obj["esc"] = max(0, u_obj["esc"] - val)
                            if d > 0:
                                u_obj["hp"] -= d
                                push_ev(turno, activo, "DANO_CRIATURA", "ETB", cid, u_obj["id"], k_obj[0], k_obj[1], d)
                                if u_obj["hp"] <= 0:
                                    push_ev(turno, rival, "MUERTE_CRIATURA", "ETB", cid, u_obj["id"], k_obj[0], k_obj[1], 0)
                                    del tablero[rival][k_obj]

            elif tipo == "ARTEFACTO":
                mana -= costo
                manos[activo].remove(cid)
                jugadas += 1
                push_ev(turno, activo, "JUGAR_CARTA", "ACCION_TURNO", cid, 0, -1, -1, costo)

                #Reemplazo automatico al exceder 4 espacios (dispara LTB)
                if len(artefactos[activo]) >= 4:
                    viejo_id = artefactos[activo].pop(0)
                    ltb = catalogo[viejo_id]["datos"].get("LTB")
                    if ltb and ltb["efecto"] == "dano_jugador":
                        hp[rival] -= ltb["valor"]
                        push_ev(turno, activo, "DANO_JUGADOR", "LTB", viejo_id, 0, -1, -1, ltb["valor"])
                artefactos[activo].append(cid)

                etb = datos.get("ETB")
                if etb and etb["efecto"] == "dano_criatura" and tablero[rival]:
                    k_obj = rng.choice(list(tablero[rival].keys()))
                    u_obj = tablero[rival][k_obj]
                    u_obj["hp"] -= etb["valor"]
                    push_ev(turno, activo, "DANO_CRIATURA", "ETB", cid, u_obj["id"], k_obj[0], k_obj[1], etb["valor"])
                    if u_obj["hp"] <= 0:
                        push_ev(turno, rival, "MUERTE_CRIATURA", "ETB", cid, u_obj["id"], k_obj[0], k_obj[1], 0)
                        del tablero[rival][k_obj]

            else:
                acc = datos["accion"]
                ef = acc["efecto"]
                val = acc["valor"]
                req = acc["objetivo"]

                if req == "CRIATURA_ENEMIGA" and not tablero[rival]:
                    continue
                if req == "CRIATURA_ALIADA" and not tablero[activo]:
                    continue

                mana -= costo
                manos[activo].remove(cid)
                jugadas += 1

                obj_id = 0
                k_obj = None
                if req == "CRIATURA_ENEMIGA":
                    k_obj = rng.choice(list(tablero[rival].keys()))
                    obj_id = tablero[rival][k_obj]["id"]
                elif req == "CRIATURA_ALIADA":
                    k_obj = rng.choice(list(tablero[activo].keys()))
                    obj_id = tablero[activo][k_obj]["id"]

                push_ev(turno, activo, "JUGAR_CARTA", "ACCION_TURNO", cid, obj_id, -1, -1, costo)

                if ef == "dano_jugador":
                    hp[rival] -= val
                    push_ev(turno, activo, "DANO_JUGADOR", "HECHIZO", cid, 0, -1, -1, val)
                elif ef == "dano_criatura" and k_obj in tablero[rival]:
                    u_obj = tablero[rival][k_obj]
                    u_obj["hp"] -= val
                    push_ev(turno, activo, "DANO_CRIATURA", "HECHIZO", cid, u_obj["id"], k_obj[0], k_obj[1], val)
                    if u_obj["hp"] <= 0:
                        push_ev(turno, rival, "MUERTE_CRIATURA", "HECHIZO", cid, u_obj["id"], k_obj[0], k_obj[1], 0)
                        del tablero[rival][k_obj]
                elif ef == "matar_criatura" and k_obj in tablero[rival]:
                    u_obj = tablero[rival][k_obj]
                    push_ev(turno, rival, "MUERTE_CRIATURA", "HECHIZO", cid, u_obj["id"], k_obj[0], k_obj[1], 0)
                    del tablero[rival][k_obj]
                elif ef in ("dano_front_enemigo", "dano_tablero_enemigo"):
                    objetivos = [k for k in list(tablero[rival].keys()) if ef == "dano_tablero_enemigo" or k[0] == 0]
                    for k_e in objetivos:
                        u_obj = tablero[rival][k_e]
                        u_obj["hp"] -= val
                        push_ev(turno, activo, "DANO_CRIATURA", "HECHIZO", cid, u_obj["id"], k_e[0], k_e[1], val)
                        if u_obj["hp"] <= 0:
                            push_ev(turno, rival, "MUERTE_CRIATURA", "HECHIZO", cid, u_obj["id"], k_e[0], k_e[1], 0)
                            del tablero[rival][k_e]
                elif ef == "robar_cartas":
                    rob = 0
                    for _ in range(val):
                        if barajas[activo]:
                            manos[activo].append(barajas[activo].pop())
                            rob += 1
                    if rob > 0:
                        push_ev(turno, activo, "ROBAR_CARTAS", "HECHIZO", cid, 0, -1, -1, rob)
                elif ef == "curar_jugador":
                    hp[activo] = min(25, hp[activo] + val)
                elif ef in ("buff_ataque", "buff_stats") and k_obj in tablero[activo]:
                    tablero[activo][k_obj]["atk"] += val
                    if ef == "buff_stats":
                        tablero[activo][k_obj]["hp"] += val
                elif ef in ("empujar_back", "jalar_front") and k_obj in tablero[rival]:
                    u_obj = tablero[rival][k_obj]
                    if val > 0:
                        u_obj["hp"] -= val
                        push_ev(turno, activo, "DANO_CRIATURA", "HECHIZO", cid, u_obj["id"], k_obj[0], k_obj[1], val)
                        if u_obj["hp"] <= 0:
                            push_ev(turno, rival, "MUERTE_CRIATURA", "HECHIZO", cid, u_obj["id"], k_obj[0], k_obj[1], 0)
                            del tablero[rival][k_obj]
                            continue
                    dest_f = 1 if ef == "empujar_back" else 0
                    if k_obj[0] != dest_f and (dest_f, k_obj[1]) not in tablero[rival]:
                        tablero[rival][(dest_f, k_obj[1])] = tablero[rival].pop(k_obj)
                        push_ev(turno, rival, "MOVER_CRIATURA", "HECHIZO", cid, u_obj["id"], dest_f, k_obj[1], 0)

        #Activa ocasional de artefacto si sobra mana
        if artefactos[activo] and hp[1] > 0 and hp[2] > 0:
            art_id = rng.choice(artefactos[activo])
            act = catalogo[art_id]["datos"].get("activa")
            c_act = catalogo[art_id]["datos"].get("costo_activa", 0)
            if act and mana >= c_act and rng.random() < 0.55:
                mana -= c_act
                if act["efecto"] == "dano_jugador":
                    hp[rival] -= act["valor"]
                    push_ev(turno, activo, "DANO_JUGADOR", "ACTIVA", art_id, 0, -1, -1, act["valor"])
                elif act["efecto"] == "robar_cartas" and barajas[activo]:
                    manos[activo].append(barajas[activo].pop())
                    push_ev(turno, activo, "ROBAR_CARTAS", "ACTIVA", art_id, 0, -1, -1, 1)
                elif act["efecto"] == "dano_criatura" and tablero[rival]:
                    k_obj = rng.choice(list(tablero[rival].keys()))
                    u_obj = tablero[rival][k_obj]
                    u_obj["hp"] -= act["valor"]
                    push_ev(turno, activo, "DANO_CRIATURA", "ACTIVA", art_id, u_obj["id"], k_obj[0], k_obj[1], act["valor"])
                    if u_obj["hp"] <= 0:
                        push_ev(turno, rival, "MUERTE_CRIATURA", "ACTIVA", art_id, u_obj["id"], k_obj[0], k_obj[1], 0)
                        del tablero[rival][k_obj]

        #Movimiento tactico ocasional de Back a Front
        if rng.random() < 0.22:
            back_units = [k for k in tablero[activo] if k[0] == 1 and not es_soporte_back(catalogo[tablero[activo][k]["id"]])]
            if back_units:
                orig_k = rng.choice(back_units)
                if (0, orig_k[1]) not in tablero[activo]:
                    u = tablero[activo].pop(orig_k)
                    tablero[activo][(0, orig_k[1])] = u
                    push_ev(turno, activo, "MOVER_CRIATURA", "ACCION_TURNO", 0, u["id"], 0, orig_k[1], 0)

        #Ventana de reaccion LIFO del rival con cartas Flash/Instantaneas
        if hp[1] > 0 and hp[2] > 0 and rng.random() < 0.45:
            reacciones = [cid for cid in manos[rival] if es_reaccion(catalogo[cid]) and catalogo[cid]["costo"] <= mana_max[rival]]
            if reacciones:
                rcid = rng.choice(reacciones)
                rcarta = catalogo[rcid]
                manos[rival].remove(rcid)
                if rcarta["tipo"] == "CRIATURA":
                    pos = casilla_libre(rival, False)
                    if pos:
                        push_ev(turno, rival, "REACCION_PILA", "REACCION", rcid, 0, pos[0], pos[1], rcarta["costo"])
                        if rng.random() < 0.12 and tablero[rival]:
                            #Simula choque/rebote en pila LIFO
                            push_ev(turno, rival, "MOVER_CRIATURA", "CHOQUE", rcid, rcid, pos[0], pos[1], 1)
                        tablero[rival][pos] = {
                            "id": rcid,
                            "atk": rcarta["datos"]["ataque_base"],
                            "hp": rcarta["datos"]["vida_base"],
                            "esc": rcarta["datos"]["generacion_escudo_base"],
                        }
                elif rcarta["tipo"] in ("HECHIZO_OFENSIVO", "HECHIZO_UTILIDAD"):
                    acc = rcarta["datos"]["accion"]
                    val = acc["valor"]
                    if acc["efecto"] == "dano_jugador":
                        push_ev(turno, rival, "REACCION_PILA", "REACCION", rcid, 0, -1, -1, val)
                        hp[activo] -= val
                        push_ev(turno, rival, "DANO_JUGADOR", "HECHIZO", rcid, 0, -1, -1, val)
                    elif acc["efecto"] in ("dano_criatura", "matar_criatura") and tablero[activo]:
                        k_obj = rng.choice(list(tablero[activo].keys()))
                        u_obj = tablero[activo][k_obj]
                        push_ev(turno, rival, "REACCION_PILA", "REACCION", rcid, u_obj["id"], -1, -1, val)
                        if acc["efecto"] == "matar_criatura":
                            push_ev(turno, activo, "MUERTE_CRIATURA", "HECHIZO", rcid, u_obj["id"], k_obj[0], k_obj[1], 0)
                            del tablero[activo][k_obj]
                        else:
                            u_obj["hp"] -= val
                            push_ev(turno, rival, "DANO_CRIATURA", "HECHIZO", rcid, u_obj["id"], k_obj[0], k_obj[1], val)
                            if u_obj["hp"] <= 0:
                                push_ev(turno, activo, "MUERTE_CRIATURA", "HECHIZO", rcid, u_obj["id"], k_obj[0], k_obj[1], 0)
                                del tablero[activo][k_obj]
                    elif acc["efecto"] == "robar_cartas" and barajas[rival]:
                        push_ev(turno, rival, "REACCION_PILA", "REACCION", rcid, 0, -1, -1, val)
                        manos[rival].append(barajas[rival].pop())
                        push_ev(turno, rival, "ROBAR_CARTAS", "HECHIZO", rcid, 0, -1, -1, 1)

        #Resolucion de combate por columnas (Frontlane fila 0)
        for col in range(4):
            if hp[1] <= 0 or hp[2] <= 0:
                break
            if (0, col) not in tablero[activo]:
                continue

            atk = tablero[activo][(0, col)]
            kws = catalogo[atk["id"]]["datos"].get("keywords", [])
            def_k = (0, col) if (0, col) in tablero[rival] else ((1, col) if (1, col) in tablero[rival] else None)

            if def_k and "FLYING" in kws and "FLYING" not in catalogo[tablero[rival][def_k]["id"]]["datos"].get("keywords", []):
                def_k = None

            if def_k is None:
                hp[rival] -= atk["atk"]
                if "LIFELINK" in kws:
                    hp[activo] += atk["atk"]
                push_ev(turno, activo, "DANO_JUGADOR", "COMBATE", atk["id"], 0, 0, col, atk["atk"])
            else:
                def_u = tablero[rival][def_k]
                dano_a_def = max(0, atk["atk"] - def_u["esc"])
                dano_a_atk = max(0, def_u["atk"] - atk["esc"])

                if dano_a_def > 0:
                    sobrante = max(0, dano_a_def - def_u["hp"]) if "TRAMPLE" in kws else 0
                    def_u["hp"] -= dano_a_def
                    push_ev(turno, activo, "DANO_CRIATURA", "COMBATE", atk["id"], def_u["id"], def_k[0], def_k[1], dano_a_def)
                    if sobrante > 0:
                        hp[rival] -= sobrante
                        push_ev(turno, activo, "DANO_JUGADOR", "COMBATE", atk["id"], 0, 0, col, sobrante)

                if dano_a_atk > 0:
                    atk["hp"] -= dano_a_atk
                    push_ev(turno, rival, "DANO_CRIATURA", "COMBATE", def_u["id"], atk["id"], 0, col, dano_a_atk)

                if def_u["hp"] <= 0:
                    push_ev(turno, rival, "MUERTE_CRIATURA", "COMBATE", atk["id"], def_u["id"], def_k[0], def_k[1], 0)
                    del tablero[rival][def_k]
                if atk["hp"] <= 0:
                    push_ev(turno, activo, "MUERTE_CRIATURA", "COMBATE", def_u["id"], atk["id"], 0, col, 0)
                    del tablero[activo][(0, col)]

    #Desempate si llega al limite de turnos
    if hp[1] > 0 and hp[2] > 0:
        if hp[1] >= hp[2]:
            hp[2] = 0
        else:
            hp[1] = 0

    ganador = 1 if hp[1] > hp[2] else 2
    return {
        "timestamp": int(ts_base),
        "ganador": ganador,
        "turnos_totales": int(max(1, turno)),
        "hp_final_j1": int(hp[1]),
        "hp_final_j2": int(hp[2]),
        "total_eventos": len(eventos),
        "mazo_j1": int(mazo_j1),
        "mazo_j2": int(mazo_j2),
        "origen": "SINTETICA",
        "eventos": eventos,
    }


def main():
    rng = random.Random(SEMILLA)
    client = None
    try:
        client, db = conectar_admin()
        catalogo = {c["_id"]: c for c in db.cartas.find()}
        mazos_ids = {m["_id"]: expandir_mazo(m) for m in db.mazos.find()}

        if len(catalogo) == 0 or len(mazos_ids) < 2:
            print("Error: faltan cartas o mazos en tcg_db.")
            return

        #Limpia sinteticas previas para que el script sea idempotente (conserva partidas REALES)
        borradas = db.partidas.delete_many({"origen": "SINTETICA"}).deleted_count
        if borradas:
            print(f"Partidas sinteticas previas limpiadas: {borradas}")

        ids_disponibles = sorted(mazos_ids.keys())
        ahora = int(time.time())
        lote = []

        for i in range(TOTAL_SINTETICAS):
            #85% enfrentamientos cruzados entre distintos arquetipos, 15% mirror matches
            if rng.random() < 0.85 and len(ids_disponibles) >= 2:
                m1, m2 = rng.sample(ids_disponibles, 2)
            else:
                m1 = rng.choice(ids_disponibles)
                m2 = m1
            ts = ahora - (TOTAL_SINTETICAS - i) * rng.randint(420, 1800)
            lote.append(simular_partida(catalogo, mazos_ids, m1, m2, ts, rng))
        
        res = db.partidas.insert_many(lote)
        print(f"Partidas sinteticas insertadas: {len(res.inserted_ids)}")

        #Exporta muestra ligera de 5 partidas en data/ para versionar en el repo
        os.makedirs("data", exist_ok=True)
        muestra = [{k: v for k, v in doc.items() if k != "_id"} for doc in lote[:5]]
        with open("data/muestra_partidas.json", "w", encoding="utf-8") as f:
            json.dump(muestra, f, indent=2)
        print("Muestra guardada en data/muestra_partidas.json")

    except BulkWriteError as err:
        print(f"Error de validacion en lote: {err.details}")
    except OperationFailure as err:
        print(f"Error de autenticacion/permisos: {err}")
    except PyMongoError as err:
        print(f"Error de MongoDB: {err}")
    finally:
        if client:
            client.close()


if __name__ == "__main__":
    main()