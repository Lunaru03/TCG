//Coleccion de telemetria de partidas + indices de rendimiento
db = db.getSiblingDB('tcg_db');

db.createCollection('partidas', {
  validator: {
    $jsonSchema: {
      bsonType: 'object',
      required: [
        'timestamp',
        'ganador',
        'turnos_totales',
        'hp_final_j1',
        'hp_final_j2',
        'total_eventos',
        'eventos'
      ],
      properties: {
        timestamp: { bsonType: ['int', 'long'], minimum: 0 },
        ganador: { enum: [0, 1, 2] },
        turnos_totales: { bsonType: 'int', minimum: 1 },
        hp_final_j1: { bsonType: 'int' },
        hp_final_j2: { bsonType: 'int' },
        total_eventos: { bsonType: 'int', minimum: 0 },
        mazo_j1: { bsonType: 'int', minimum: 1 },
        mazo_j2: { bsonType: 'int', minimum: 1 },
        origen: { enum: ['REAL', 'SINTETICA'] },
        archivo_origen: { bsonType: 'string' },
        eventos: {
          bsonType: 'array',
          items: {
            bsonType: 'object',
            required: [
              'seq',
              'turno',
              'jugador_id',
              'tipo',
              'causa',
              'carta_origen_id',
              'carta_objetivo_id',
              'fila',
              'col',
              'valor'
            ],
            properties: {
              seq: { bsonType: 'int', minimum: 1 },
              turno: { bsonType: 'int', minimum: 1 },
              jugador_id: { enum: [1, 2] },
              tipo: {
                enum: [
                  'JUGAR_CARTA',
                  'REACCION_PILA',
                  'MOVER_CRIATURA',
                  'DANO_CRIATURA',
                  'DANO_JUGADOR',
                  'MUERTE_CRIATURA',
                  'ROBAR_CARTAS'
                ]
              },
              causa: {
                enum: [
                  'ACCION_TURNO',
                  'REACCION',
                  'COMBATE',
                  'HECHIZO',
                  'ETB',
                  'LTB',
                  'ACTIVA',
                  'PASIVA',
                  'CHOQUE',
                  'REGLA'
                ]
              },
              carta_origen_id: { bsonType: 'int', minimum: 0 },
              carta_objetivo_id: { bsonType: 'int', minimum: 0 },
              fila: { bsonType: 'int', minimum: -1, maximum: 1 },
              col: { bsonType: 'int', minimum: -1, maximum: 3 },
              valor: { bsonType: 'int', minimum: 0 }
            }
          }
        }
      }
    }
  }
});

//Indices en catalogo y mazos
db.cartas.createIndex({ tipo: 1, costo: 1 }, { name: 'idx_cartas_tipo_costo' });
db.cartas.createIndex({ 'datos.keywords': 1 }, { name: 'idx_cartas_keywords' });
db.mazos.createIndex({ 'composicion.carta_id': 1 }, { name: 'idx_mazos_carta_id' });

//Indices compuestos y multikey en partidas para pipelines de metagame
db.partidas.createIndex({ timestamp: -1 }, { name: 'idx_partidas_timestamp' });
db.partidas.createIndex({ ganador: 1, mazo_j1: 1, mazo_j2: 1 }, { name: 'idx_partidas_winrate' });
db.partidas.createIndex({ origen: 1, turnos_totales: 1 }, { name: 'idx_partidas_origen_turnos' });
db.partidas.createIndex({ 'eventos.tipo': 1, 'eventos.carta_origen_id': 1 }, { name: 'idx_eventos_tipo_carta' });
db.partidas.createIndex({ 'eventos.tipo': 1, 'eventos.causa': 1 }, { name: 'idx_eventos_tipo_causa' });
db.partidas.createIndex({ 'eventos.fila': 1, 'eventos.col': 1 }, { name: 'idx_eventos_tablero' });

print('Coleccion partidas e indices creados correctamente');