//Consultas de agregacion nativas en mongosh para analitica de metagame (tcg_db)
db = db.getSiblingDB('tcg_db');

print('=== 1. WINRATE Y DURACION PROMEDIO POR MAZO ===');
printjson(
  db.partidas.aggregate([
    { $match: { ganador: { $in: [1, 2] }, mazo_j1: { $exists: true }, mazo_j2: { $exists: true } } },
    {
      $project: {
        participaciones: [
          {
            mazo_id: '$mazo_j1',
            gano: { $cond: [{ $eq: ['$ganador', 1] }, 1, 0] },
            turnos: '$turnos_totales',
            hp_final: '$hp_final_j1'
          },
          {
            mazo_id: '$mazo_j2',
            gano: { $cond: [{ $eq: ['$ganador', 2] }, 1, 0] },
            turnos: '$turnos_totales',
            hp_final: '$hp_final_j2'
          }
        ]
      }
    },
    { $unwind: '$participaciones' },
    {
      $group: {
        _id: '$participaciones.mazo_id',
        partidas: { $sum: 1 },
        victorias: { $sum: '$participaciones.gano' },
        turnos_prom: { $avg: '$participaciones.turnos' }
      }
    },
    { $lookup: { from: 'mazos', localField: '_id', foreignField: '_id', as: 'mazo' } },
    { $unwind: { path: '$mazo', preserveNullAndEmptyArrays: true } },
    {
      $project: {
        _id: 0,
        mazo_id: '$_id',
        nombre: { $ifNull: ['$mazo.nombre', 'Desconocido'] },
        partidas: 1,
        victorias: 1,
        winrate: { $round: [{ $multiply: [{ $divide: ['$victorias', '$partidas'] }, 100] }, 2] },
        turnos_prom: { $round: ['$turnos_prom', 2] }
      }
    },
    { $sort: { winrate: -1 } }
  ]).toArray()
);

print('=== 2. MATRIZ DE ENFRENTAMIENTOS CRUZADOS (TOP 10 CRUCES) ===');
printjson(
  db.partidas.aggregate([
    { $match: { ganador: { $in: [1, 2] }, mazo_j1: { $exists: true }, mazo_j2: { $exists: true } } },
    {
      $project: {
        cruces: [
          { propio: '$mazo_j1', rival: '$mazo_j2', gano: { $cond: [{ $eq: ['$ganador', 1] }, 1, 0] } },
          { propio: '$mazo_j2', rival: '$mazo_j1', gano: { $cond: [{ $eq: ['$ganador', 2] }, 1, 0] } }
        ]
      }
    },
    { $unwind: '$cruces' },
    {
      $group: {
        _id: { propio: '$cruces.propio', rival: '$cruces.rival' },
        partidas: { $sum: 1 },
        victorias: { $sum: '$cruces.gano' }
      }
    },
    { $lookup: { from: 'mazos', localField: '_id.propio', foreignField: '_id', as: 'm_propio' } },
    { $lookup: { from: 'mazos', localField: '_id.rival', foreignField: '_id', as: 'm_rival' } },
    {
      $project: {
        _id: 0,
        mazo_propio: { $arrayElemAt: ['$m_propio.nombre', 0] },
        mazo_rival: { $arrayElemAt: ['$m_rival.nombre', 0] },
        partidas: 1,
        winrate: { $round: [{ $multiply: [{ $divide: ['$victorias', '$partidas'] }, 100] }, 1] }
      }
    },
    { $sort: { winrate: -1, partidas: -1 } },
    { $limit: 10 }
  ]).toArray()
);

print('=== 3. TOP 10 CARTAS POR PLAYED WINRATE ===');
printjson(
  db.partidas.aggregate([
    { $match: { ganador: { $in: [1, 2] } } },
    { $unwind: '$eventos' },
    { $match: { 'eventos.tipo': { $in: ['JUGAR_CARTA', 'REACCION_PILA'] }, 'eventos.carta_origen_id': { $gt: 0 } } },
    {
      $group: {
        _id: { partida: '$_id', carta_id: '$eventos.carta_origen_id', jugador: '$eventos.jugador_id' },
        gano: { $first: { $cond: [{ $eq: ['$ganador', '$eventos.jugador_id'] }, 1, 0] } },
        usos: { $sum: 1 }
      }
    },
    {
      $group: {
        _id: '$_id.carta_id',
        partidas_jugadas: { $sum: 1 },
        victorias: { $sum: '$gano' },
        usos_totales: { $sum: '$usos' }
      }
    },
    { $match: { partidas_jugadas: { $gte: 10 } } },
    { $lookup: { from: 'cartas', localField: '_id', foreignField: '_id', as: 'carta' } },
    { $unwind: '$carta' },
    {
      $project: {
        _id: 0,
        carta_id: '$_id',
        nombre: '$carta.nombre',
        tipo: '$carta.tipo',
        partidas_jugadas: 1,
        usos_totales: 1,
        played_winrate: { $round: [{ $multiply: [{ $divide: ['$victorias', '$partidas_jugadas'] }, 100] }, 2] }
      }
    },
    { $sort: { played_winrate: -1 } },
    { $limit: 10 }
  ]).toArray()
);

print('=== 4. TABLERO 2x4 Y DANO POR CAUSA ($facet) ===');
printjson(
  db.partidas.aggregate([
    { $unwind: '$eventos' },
    {
      $facet: {
        casillas: [
          { $match: { 'eventos.fila': { $gte: 0 }, 'eventos.col': { $gte: 0 }, 'eventos.tipo': 'JUGAR_CARTA' } },
          { $group: { _id: { fila: '$eventos.fila', col: '$eventos.col' }, invocaciones: { $sum: 1 } } },
          { $sort: { '_id.fila': 1, '_id.col': 1 } }
        ],
        dano_por_causa: [
          { $match: { 'eventos.tipo': { $in: ['DANO_CRIATURA', 'DANO_JUGADOR'] } } },
          { $group: { _id: { causa: '$eventos.causa', tipo: '$eventos.tipo' }, dano_total: { $sum: '$eventos.valor' } } },
          { $sort: { dano_total: -1 } }
        ]
      }
    }
  ]).toArray()
);

print('=== 5. PILA LIFO POR VENTANA DE TURNO ($bucket) ===');
printjson(
  db.partidas.aggregate([
    { $unwind: '$eventos' },
    { $match: { 'eventos.tipo': 'REACCION_PILA', 'eventos.carta_origen_id': { $gt: 0 } } },
    {
      $bucket: {
        groupBy: '$eventos.turno',
        boundaries: [1, 3, 5, 7, 9, 12, 25],
        default: '25+',
        output: { reacciones: { $sum: 1 } }
      }
    }
  ]).toArray()
);

print('=== 6. CURVA DE MANA Y DISTRIBUCION DEL CATALOGO ($facet + $bucket) ===');
printjson(
  db.cartas.aggregate([
    {
      $facet: {
        por_tipo: [
          { $group: { _id: '$tipo', cantidad: { $sum: 1 }, costo_prom: { $avg: '$costo' } } },
          { $sort: { cantidad: -1 } }
        ],
        curva_mana: [
          {
            $bucket: {
              groupBy: '$costo',
              boundaries: [0, 1, 2, 3, 4, 5, 10],
              default: '10+',
              output: { cartas: { $sum: 1 } }
            }
          }
        ]
      }
    }
  ]).toArray()
);

print('=== 7. VERIFICACION DE INDICE COMPUESTO (EXPLAIN) ===');
const exp = db.partidas.find({ origen: 'SINTETICA', turnos_totales: { $gte: 8 } }).explain('executionStats');
printjson({
  stage: exp.queryPlanner.winningPlan.inputStage.stage,
  indexName: exp.queryPlanner.winningPlan.inputStage.indexName,
  nReturned: exp.executionStats.nReturned,
  totalKeysExamined: exp.executionStats.totalKeysExamined,
  totalDocsExamined: exp.executionStats.totalDocsExamined,
  executionTimeMillis: exp.executionStats.executionTimeMillis
});