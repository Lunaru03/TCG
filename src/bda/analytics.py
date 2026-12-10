def _filtro_origen(origen):
    if origen in ("REAL", "SINTETICA"):
        return {"origen": origen}
    return {}


def kpis_generales(db, origen=None):
    """Resumen global de partidas, eventos y duracion media."""
    pipeline = []
    filtro = _filtro_origen(origen)
    if filtro:
        pipeline.append({"$match": filtro})

    pipeline.append({
        "$group": {
            "_id": None,
            "total_partidas": {"$sum": 1},
            "total_eventos": {"$sum": "$total_eventos"},
            "turnos_promedio": {"$avg": "$turnos_totales"},
            "partidas_reales": {"$sum": {"$cond": [{"$eq": ["$origen", "REAL"]}, 1, 0]}},
            "victorias_j1": {"$sum": {"$cond": [{"$eq": ["$ganador", 1]}, 1, 0]}},
        }
    })
    res = list(db.partidas.aggregate(pipeline))
    if not res:
        return {
            "total_partidas": 0,
            "total_eventos": 0,
            "turnos_promedio": 0.0,
            "partidas_reales": 0,
            "winrate_j1": 0.0,
        }
    row = res[0]
    tot = row["total_partidas"] or 1
    row["winrate_j1"] = round((row["victorias_j1"] / tot) * 100.0, 2)
    row["turnos_promedio"] = round(row["turnos_promedio"] or 0.0, 2)
    return row


#Pipeline 1: Winrate y duracion promedio por arquetipo de mazo
def pipeline_winrate_mazos(db, origen=None):
    match_stage = {"ganador": {"$in": [1, 2]}, "mazo_j1": {"$exists": True}, "mazo_j2": {"$exists": True}}
    match_stage.update(_filtro_origen(origen))

    pipeline = [
        {"$match": match_stage},
        {
            "$project": {
                "participaciones": [
                    {
                        "mazo_id": "$mazo_j1",
                        "gano": {"$cond": [{"$eq": ["$ganador", 1]}, 1, 0]},
                        "turnos": "$turnos_totales",
                        "hp_final": "$hp_final_j1",
                    },
                    {
                        "mazo_id": "$mazo_j2",
                        "gano": {"$cond": [{"$eq": ["$ganador", 2]}, 1, 0]},
                        "turnos": "$turnos_totales",
                        "hp_final": "$hp_final_j2",
                    },
                ]
            }
        },
        {"$unwind": "$participaciones"},
        {
            "$group": {
                "_id": "$participaciones.mazo_id",
                "partidas": {"$sum": 1},
                "victorias": {"$sum": "$participaciones.gano"},
                "turnos_prom": {"$avg": "$participaciones.turnos"},
                "hp_prom_victoria": {
                    "$avg": {
                        "$cond": [
                            {"$eq": ["$participaciones.gano", 1]},
                            "$participaciones.hp_final",
                            None,
                        ]
                    }
                },
            }
        },
        {
            "$lookup": {
                "from": "mazos",
                "localField": "_id",
                "foreignField": "_id",
                "as": "mazo",
            }
        },
        {"$unwind": {"path": "$mazo", "preserveNullAndEmptyArrays": True}},
        {
            "$project": {
                "_id": 0,
                "mazo_id": "$_id",
                "nombre": {"$ifNull": ["$mazo.nombre", {"$concat": ["Mazo #", {"$toString": "$_id"}]}]},
                "partidas": 1,
                "victorias": 1,
                "winrate": {"$round": [{"$multiply": [{"$divide": ["$victorias", "$partidas"]}, 100]}, 2]},
                "turnos_prom": {"$round": ["$turnos_prom", 2]},
                "hp_prom_victoria": {"$round": [{"$ifNull": ["$hp_prom_victoria", 0]}, 2]},
            }
        },
        {"$sort": {"winrate": -1, "partidas": -1}},
    ]
    return list(db.partidas.aggregate(pipeline))


#Pipeline 2: Matriz de enfrentamientos cruzados entre arquetipos (MxM)
def pipeline_matriz_matchups(db, origen=None):
    match_stage = {"ganador": {"$in": [1, 2]}, "mazo_j1": {"$exists": True}, "mazo_j2": {"$exists": True}}
    match_stage.update(_filtro_origen(origen))

    pipeline = [
        {"$match": match_stage},
        {
            "$project": {
                "cruces": [
                    {
                        "propio": "$mazo_j1",
                        "rival": "$mazo_j2",
                        "gano": {"$cond": [{"$eq": ["$ganador", 1]}, 1, 0]},
                    },
                    {
                        "propio": "$mazo_j2",
                        "rival": "$mazo_j1",
                        "gano": {"$cond": [{"$eq": ["$ganador", 2]}, 1, 0]},
                    },
                ]
            }
        },
        {"$unwind": "$cruces"},
        {
            "$group": {
                "_id": {"propio": "$cruces.propio", "rival": "$cruces.rival"},
                "partidas": {"$sum": 1},
                "victorias": {"$sum": "$cruces.gano"},
            }
        },
        {
            "$lookup": {
                "from": "mazos",
                "localField": "_id.propio",
                "foreignField": "_id",
                "as": "m_propio",
            }
        },
        {
            "$lookup": {
                "from": "mazos",
                "localField": "_id.rival",
                "foreignField": "_id",
                "as": "m_rival",
            }
        },
        {
            "$project": {
                "_id": 0,
                "mazo_propio": {"$ifNull": [{"$arrayElemAt": ["$m_propio.nombre", 0]}, "Desconocido"]},
                "mazo_rival": {"$ifNull": [{"$arrayElemAt": ["$m_rival.nombre", 0]}, "Desconocido"]},
                "partidas": 1,
                "victorias": 1,
                "winrate": {"$round": [{"$multiply": [{"$divide": ["$victorias", "$partidas"]}, 100]}, 1]},
            }
        },
        {"$sort": {"mazo_propio": 1, "mazo_rival": 1}},
    ]
    return list(db.partidas.aggregate(pipeline))


#Pipeline 3: Impacto real de cartas (Played Winrate sin doble conteo por partida)
def pipeline_impacto_cartas(db, origen=None, tipo_filtro=None, min_partidas=5, limite=25):
    match_stage = {"ganador": {"$in": [1, 2]}}
    match_stage.update(_filtro_origen(origen))

    pipeline = [
        {"$match": match_stage},
        {"$unwind": "$eventos"},
        {
            "$match": {
                "eventos.tipo": {"$in": ["JUGAR_CARTA", "REACCION_PILA"]},
                "eventos.carta_origen_id": {"$gt": 0},
            }
        },
        #Agrupa primero por (partida, carta, jugador) para contar 1 victoria/derrota por partida jugada
        {
            "$group": {
                "_id": {
                    "partida": "$_id",
                    "carta_id": "$eventos.carta_origen_id",
                    "jugador": "$eventos.jugador_id",
                },
                "gano": {"$first": {"$cond": [{"$eq": ["$ganador", "$eventos.jugador_id"]}, 1, 0]}},
                "usos_en_partida": {"$sum": 1},
                "primer_turno": {"$min": "$eventos.turno"},
            }
        },
        {
            "$group": {
                "_id": "$_id.carta_id",
                "partidas_jugadas": {"$sum": 1},
                "victorias": {"$sum": "$gano"},
                "usos_totales": {"$sum": "$usos_en_partida"},
                "turno_promedio": {"$avg": "$primer_turno"},
            }
        },
        {"$match": {"partidas_jugadas": {"$gte": int(min_partidas)}}},
        {
            "$lookup": {
                "from": "cartas",
                "localField": "_id",
                "foreignField": "_id",
                "as": "carta",
            }
        },
        {"$unwind": "$carta"},
    ]

    if tipo_filtro and tipo_filtro != "TODAS":
        pipeline.append({"$match": {"carta.tipo": tipo_filtro}})

    pipeline.extend([
        {
            "$project": {
                "_id": 0,
                "carta_id": "$_id",
                "nombre": "$carta.nombre",
                "tipo": "$carta.tipo",
                "costo": "$carta.costo",
                "partidas_jugadas": 1,
                "usos_totales": 1,
                "played_winrate": {
                    "$round": [{"$multiply": [{"$divide": ["$victorias", "$partidas_jugadas"]}, 100]}, 2]
                },
                "turno_promedio": {"$round": ["$turno_promedio", 2]},
            }
        },
        {"$sort": {"played_winrate": -1, "usos_totales": -1}},
        {"$limit": int(limite)},
    ])
    return list(db.partidas.aggregate(pipeline))


#Pipeline 4: Mapa de calor del tablero 2x4 y desglose de dano/muertes por causa ($facet)
def pipeline_tablero_y_letalidad(db, origen=None):
    pipeline = []
    filtro = _filtro_origen(origen)
    if filtro:
        pipeline.append({"$match": filtro})

    pipeline.extend([
        {"$unwind": "$eventos"},
        {
            "$facet": {
                "casillas": [
                    {
                        "$match": {
                            "eventos.fila": {"$gte": 0},
                            "eventos.col": {"$gte": 0},
                            "eventos.tipo": {"$in": ["JUGAR_CARTA", "DANO_CRIATURA", "MUERTE_CRIATURA"]},
                        }
                    },
                    {
                        "$group": {
                            "_id": {"fila": "$eventos.fila", "col": "$eventos.col"},
                            "invocaciones": {
                                "$sum": {"$cond": [{"$eq": ["$eventos.tipo", "JUGAR_CARTA"]}, 1, 0]}
                            },
                            "dano_recibido": {
                                "$sum": {"$cond": [{"$eq": ["$eventos.tipo", "DANO_CRIATURA"]}, "$eventos.valor", 0]}
                            },
                            "muertes": {
                                "$sum": {"$cond": [{"$eq": ["$eventos.tipo", "MUERTE_CRIATURA"]}, 1, 0]}
                            },
                        }
                    },
                    {
                        "$project": {
                            "_id": 0,
                            "fila": "$_id.fila",
                            "col": "$_id.col",
                            "invocaciones": 1,
                            "dano_recibido": 1,
                            "muertes": 1,
                        }
                    },
                    {"$sort": {"fila": 1, "col": 1}},
                ],
                "dano_por_causa": [
                    {"$match": {"eventos.tipo": {"$in": ["DANO_CRIATURA", "DANO_JUGADOR"]}}},
                    {
                        "$group": {
                            "_id": {"causa": "$eventos.causa", "tipo": "$eventos.tipo"},
                            "dano_total": {"$sum": "$eventos.valor"},
                            "eventos": {"$sum": 1},
                        }
                    },
                    {
                        "$project": {
                            "_id": 0,
                            "causa": "$_id.causa",
                            "objetivo": {"$cond": [{"$eq": ["$_id.tipo", "DANO_JUGADOR"]}, "Jugador", "Criatura"]},
                            "dano_total": 1,
                            "eventos": 1,
                        }
                    },
                    {"$sort": {"dano_total": -1}},
                ],
                "muertes_por_causa": [
                    {"$match": {"eventos.tipo": "MUERTE_CRIATURA"}},
                    {"$group": {"_id": "$eventos.causa", "muertes": {"$sum": 1}}},
                    {"$project": {"_id": 0, "causa": "$_id", "muertes": 1}},
                    {"$sort": {"muertes": -1}},
                ],
            }
        },
    ])

    res = list(db.partidas.aggregate(pipeline))
    return res[0] if res else {"casillas": [], "dano_por_causa": [], "muertes_por_causa": []}


#Pipeline 5: Analitica de la pila LIFO (reacciones Flash/Instantaneas por carta y rango de turno)
def pipeline_pila_lifo(db, origen=None):
    pipeline = []
    filtro = _filtro_origen(origen)
    if filtro:
        pipeline.append({"$match": filtro})

    pipeline.extend([
        {"$unwind": "$eventos"},
        {"$match": {"eventos.tipo": "REACCION_PILA", "eventos.carta_origen_id": {"$gt": 0}}},
        {
            "$facet": {
                "top_reacciones": [
                    {
                        "$group": {
                            "_id": "$eventos.carta_origen_id",
                            "usos_lifo": {"$sum": 1},
                            "turno_prom": {"$avg": "$eventos.turno"},
                            "victorias": {
                                "$sum": {"$cond": [{"$eq": ["$ganador", "$eventos.jugador_id"]}, 1, 0]}
                            },
                        }
                    },
                    {
                        "$lookup": {
                            "from": "cartas",
                            "localField": "_id",
                            "foreignField": "_id",
                            "as": "carta",
                        }
                    },
                    {"$unwind": "$carta"},
                    {
                        "$project": {
                            "_id": 0,
                            "nombre": "$carta.nombre",
                            "tipo": "$carta.tipo",
                            "costo": "$carta.costo",
                            "usos_lifo": 1,
                            "turno_prom": {"$round": ["$turno_prom", 2]},
                            "winrate_reaccion": {
                                "$round": [{"$multiply": [{"$divide": ["$victorias", "$usos_lifo"]}, 100]}, 2]
                            },
                        }
                    },
                    {"$sort": {"usos_lifo": -1}},
                    {"$limit": 12},
                ],
                "por_ventana_turno": [
                    {
                        "$bucket": {
                            "groupBy": "$eventos.turno",
                            "boundaries": [1, 3, 5, 7, 9, 12, 25],
                            "default": "25+",
                            "output": {"reacciones": {"$sum": 1}},
                        }
                    }
                ],
            }
        },
    ])

    res = list(db.partidas.aggregate(pipeline))
    return res[0] if res else {"top_reacciones": [], "por_ventana_turno": []}


#Pipeline 6: Perfil estructural del catalogo (curva de mana, facciones y keywords con $facet/$bucket)
def pipeline_catalogo_estructural(db):
    pipeline = [
        {
            "$facet": {
                "por_tipo": [
                    {
                        "$group": {
                            "_id": "$tipo",
                            "cantidad": {"$sum": 1},
                            "costo_prom": {"$avg": "$costo"},
                            "costo_max": {"$max": "$costo"},
                        }
                    },
                    {
                        "$project": {
                            "_id": 0,
                            "tipo": "$_id",
                            "cantidad": 1,
                            "costo_prom": {"$round": ["$costo_prom", 2]},
                            "costo_max": 1,
                        }
                    },
                    {"$sort": {"cantidad": -1}},
                ],
                "curva_mana": [
                    {
                        "$bucket": {
                            "groupBy": "$costo",
                            "boundaries": [0, 1, 2, 3, 4, 5, 10],
                            "default": "10+",
                            "output": {"cartas": {"$sum": 1}},
                        }
                    }
                ],
                "keywords": [
                    {"$match": {"tipo": "CRIATURA"}},
                    {"$unwind": "$datos.keywords"},
                    {"$group": {"_id": "$datos.keywords", "criaturas": {"$sum": 1}}},
                    {"$project": {"_id": 0, "keyword": "$_id", "criaturas": 1}},
                    {"$sort": {"criaturas": -1}},
                ],
            }
        }
    ]
    res = list(db.cartas.aggregate(pipeline))
    return res[0] if res else {"por_tipo": [], "curva_mana": [], "keywords": []}