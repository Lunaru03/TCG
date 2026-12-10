#!/usr/bin/env bash
set -e

CONTENEDOR="tcg_mongo"
MONGO_USER="${MONGO_ANALISTA_USER:-tcg_analista}"
MONGO_PASS="${MONGO_ANALISTA_PASS:-AnalistaTcg2026!}"
mkdir -p assets

docker exec "$CONTENEDOR" mongosh --quiet -u "$MONGO_USER" -p "$MONGO_PASS" \
  --authenticationDatabase tcg_db tcg_db \
  --eval "print(JSON.stringify(db.cartas.find().sort({_id: 1}).toArray(), null, 2))" \
  > assets/cartas.json

docker exec "$CONTENEDOR" mongosh --quiet -u "$MONGO_USER" -p "$MONGO_PASS" \
  --authenticationDatabase tcg_db tcg_db \
  --eval "print(JSON.stringify(db.mazos.find().sort({_id: 1}).toArray(), null, 2))" \
  > assets/mazos.json

echo "Exportado: assets/cartas.json y assets/mazos.json"
