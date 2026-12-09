#!/usr/bin/env bash
set -e

CONTENEDOR="tcg_mongo"
mkdir -p assets

docker exec "$CONTENEDOR" mongosh --quiet tcg_db \
  --eval "print(JSON.stringify(db.cartas.find().sort({_id: 1}).toArray(), null, 2))" \
  > assets/cartas.json

docker exec "$CONTENEDOR" mongosh --quiet tcg_db \
  --eval "print(JSON.stringify(db.mazos.find().sort({_id: 1}).toArray(), null, 2))" \
  > assets/mazos.json

echo "Exportado: assets/cartas.json y assets/mazos.json"
