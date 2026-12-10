import json
import os
from urllib.parse import quote_plus
from bson import ObjectId
from dotenv import load_dotenv
from pymongo import MongoClient
from pymongo.errors import (
    DuplicateKeyError,
    OperationFailure,
    PyMongoError,
    WriteError,
)

load_dotenv()

EFECTOS_VALIDOS = [
    "robar_cartas",
    "dano_jugador",
    "dano_criatura",
    "matar_criatura",
    "curar_jugador",
    "ganar_mana",
    "buff_ataque",
    "buff_vida",
    "buff_stats",
    "dar_escudo",
    "empujar_back",
    "jalar_front",
    "retirar_aliado",
    "enroque_aliado",
    "avanzar_aliado",
    "dano_front_enemigo",
    "dano_tablero_enemigo",
    "buff_tablero_aliado",
    "escudo_front_aliado",
    "pasiva_buff_frente",
    "pasiva_escudo_frente",
]

OBJETIVOS_VALIDOS = [
    "NINGUNO",
    "CRIATURA_ENEMIGA",
    "CRIATURA_ALIADA",
    "CUALQUIER_CRIATURA",
]

KEYWORDS_VALIDAS = [
    "RUSH",
    "VIGILANCE",
    "LIFELINK",
    "DEATHTOUCH",
    "TRAMPLE",
    "FLYING",
    "FLASH",
    "SHIELD",
]

TIPOS_CARTA = [
    "CRIATURA",
    "HECHIZO_OFENSIVO",
    "HECHIZO_UTILIDAD",
    "ARTEFACTO",
]


class ErrorBD(Exception):
    """Excepcion de dominio para traducir errores de MongoDB a la interfaz."""


def conectar_mongo(usuario, password, host=None, port=None, db_name=None):
    """Abre una conexion autenticada y devuelve (client, db, roles)."""
    host = host or os.getenv("MONGO_HOST", "localhost")
    port = port or os.getenv("MONGO_PORT", "27017")
    db_name = db_name or os.getenv("MONGO_DB", "tcg_db")

    u_enc = quote_plus(usuario.strip())
    p_enc = quote_plus(password)
    uri = f"mongodb://{u_enc}:{p_enc}@{host}:{port}/{db_name}?authSource={db_name}"

    client = None
    try:
        client = MongoClient(uri, serverSelectionTimeoutMS=4000)
        client.admin.command("ping")
        db = client[db_name]

        #Consulta los roles efectivos que MongoDB le asigno a esta sesion
        status = db.command("connectionStatus")
        roles_raw = status.get("authInfo", {}).get("authenticatedUserRoles", [])
        roles = [r.get("role", "") for r in roles_raw if r.get("db") == db_name]
        return client, db, roles
    except OperationFailure as err:
        if client:
            client.close()
        raise ErrorBD(f"Autenticacion rechazada por MongoDB: {err.details.get('errmsg', str(err))}") from err
    except PyMongoError as err:
        if client:
            client.close()
        raise ErrorBD(f"No se pudo conectar con MongoDB ({host}:{port}): {err}") from err


def cerrar_conexion(client):
    if client is not None:
        client.close()


def _manejar_error_escritura(err, contexto):
    if isinstance(err, DuplicateKeyError):
        raise ErrorBD(f"Clave duplicada al {contexto}: el _id ya existe.") from err
    if isinstance(err, WriteError):
        det = err.details or {}
        raise ErrorBD(f"Validacion $jsonSchema rechazada al {contexto}: {det.get('errmsg', str(err))}") from err
    if isinstance(err, OperationFailure):
        if err.code == 13:
            raise ErrorBD(
                f"Permiso denegado (RBAC - codigo 13) al {contexto}: "
                "el usuario actual solo tiene rol de lectura."
            ) from err
        raise ErrorBD(f"Operacion rechazada al {contexto}: {err}") from err
    raise ErrorBD(f"Error de MongoDB al {contexto}: {err}") from err


def siguiente_id(db, coleccion):
    ultimo = db[coleccion].find_one(sort=[("_id", -1)], projection={"_id": 1})
    return int(ultimo["_id"]) + 1 if ultimo else 1


# ==================== CRUD DE CARTAS ====================

def listar_cartas(db, tipo=None, busqueda=""):
    filtro = {}
    if tipo and tipo != "TODAS":
        filtro["tipo"] = tipo
    if busqueda.strip():
        filtro["nombre"] = {"$regex": busqueda.strip(), "$options": "i"}
    try:
        return list(db.cartas.find(filtro).sort("_id", 1))
    except PyMongoError as err:
        _manejar_error_escritura(err, "listar cartas")


def crear_carta(db, documento):
    try:
        res = db.cartas.insert_one(documento)
        return res.inserted_id
    except PyMongoError as err:
        _manejar_error_escritura(err, "crear carta")


def actualizar_carta(db, carta_id, cambios):
    try:
        res = db.cartas.update_one({"_id": int(carta_id)}, {"$set": cambios})
        return res.modified_count
    except PyMongoError as err:
        _manejar_error_escritura(err, "actualizar carta")


def eliminar_carta(db, carta_id):
    cid = int(carta_id)
    try:
        mazos_uso = list(db.mazos.find({"composicion.carta_id": cid}, {"nombre": 1}))
        if mazos_uso:
            nombres = ", ".join(m["nombre"] for m in mazos_uso)
            raise ErrorBD(f"No se puede eliminar la carta #{cid}: esta en uso en los mazos ({nombres}).")
        res = db.cartas.delete_one({"_id": cid})
        return res.deleted_count
    except ErrorBD:
        raise
    except PyMongoError as err:
        _manejar_error_escritura(err, "eliminar carta")


# ==================== CRUD DE MAZOS ====================

def listar_mazos(db):
    try:
        return list(db.mazos.find().sort("_id", 1))
    except PyMongoError as err:
        _manejar_error_escritura(err, "listar mazos")


def crear_mazo(db, documento):
    try:
        res = db.mazos.insert_one(documento)
        return res.inserted_id
    except PyMongoError as err:
        _manejar_error_escritura(err, "crear mazo")


def actualizar_mazo(db, mazo_id, nombre, descripcion, composicion):
    try:
        res = db.mazos.update_one(
            {"_id": int(mazo_id)},
            {"$set": {"nombre": nombre, "descripcion": descripcion, "composicion": composicion}},
        )
        return res.modified_count
    except PyMongoError as err:
        _manejar_error_escritura(err, "actualizar mazo")


def eliminar_mazo(db, mazo_id):
    mid = int(mazo_id)
    try:
        res = db.mazos.delete_one({"_id": mid})
        return res.deleted_count
    except PyMongoError as err:
        _manejar_error_escritura(err, "eliminar mazo")


# ==================== CRUD DE PARTIDAS E INGESTA ====================

def listar_partidas(db, origen=None, limite=50):
    filtro = {}
    if origen in ("REAL", "SINTETICA"):
        filtro["origen"] = origen
    try:
        proyeccion = {
            "timestamp": 1,
            "ganador": 1,
            "turnos_totales": 1,
            "hp_final_j1": 1,
            "hp_final_j2": 1,
            "total_eventos": 1,
            "mazo_j1": 1,
            "mazo_j2": 1,
            "origen": 1,
            "archivo_origen": 1,
        }
        return list(db.partidas.find(filtro, proyeccion).sort("timestamp", -1).limit(int(limite)))
    except PyMongoError as err:
        _manejar_error_escritura(err, "listar partidas")


def insertar_partida_real(db, doc, nombre_archivo, mazo_j1=1, mazo_j2=2):
    try:
        if nombre_archivo and db.partidas.find_one({"archivo_origen": nombre_archivo}):
            raise ErrorBD(f"La partida '{nombre_archivo}' ya fue registrada previamente.")

        doc_limpio = dict(doc)
        doc_limpio.pop("_id", None)
        doc_limpio["mazo_j1"] = int(mazo_j1)
        doc_limpio["mazo_j2"] = int(mazo_j2)
        doc_limpio["origen"] = "REAL"
        doc_limpio["archivo_origen"] = nombre_archivo
        doc_limpio["total_eventos"] = int(len(doc_limpio.get("eventos", [])))

        res = db.partidas.insert_one(doc_limpio)
        return str(res.inserted_id)
    except ErrorBD:
        raise
    except PyMongoError as err:
        _manejar_error_escritura(err, "importar partida JSON")


def eliminar_partida(db, partida_oid):
    try:
        res = db.partidas.delete_one({"_id": ObjectId(partida_oid)})
        return res.deleted_count
    except PyMongoError as err:
        _manejar_error_escritura(err, "eliminar partida")


def exportar_assets_juego(db, carpeta_assets="assets"):
    """Sincroniza cartas y mazos desde MongoDB hacia assets/*.json para el ejecutable en C."""
    try:
        os.makedirs(carpeta_assets, exist_ok=True)
        cartas = list(db.cartas.find().sort("_id", 1))
        mazos = list(db.mazos.find().sort("_id", 1))

        ruta_cartas = os.path.join(carpeta_assets, "cartas.json")
        ruta_mazos = os.path.join(carpeta_assets, "mazos.json")

        with open(ruta_cartas, "w", encoding="utf-8") as f:
            json.dump(cartas, f, indent=2, ensure_ascii=False)
        with open(ruta_mazos, "w", encoding="utf-8") as f:
            json.dump(mazos, f, indent=2, ensure_ascii=False)

        return len(cartas), len(mazos)
    except (OSError, PyMongoError) as err:
        raise ErrorBD(f"Error al exportar JSON hacia {carpeta_assets}/: {err}") from err