# El Conclave de las Cuatro Sendas — TCG 3D y Analitica de Metagame (NoSQL)

Sistema integrado compuesto por un videojuego de cartas coleccionables (TCG) en 3D desarrollado en **C + Raylib** y una plataforma de **Analitica de Metagame y Gestion de Balance** construida sobre **MongoDB, Docker y Python (PyMongo, Streamlit y Plotly)**.

El motor del juego consume dinamicamente el catalogo de cartas y mazos exportados desde MongoDB en formato JSON y genera logs estructurados por partida (`logs/partida_*.json`), los cuales son ingeridos, validados y analizados mediante pipelines de agregacion NoSQL.

---

## Arquitectura y estructura del repositorio

```text
TCG/
├── src/
│   ├── core/          # Motor logico TCG en C, pila LIFO, cargador cJSON y exportador de logs
│   ├── render/        # Escena 3D en Raylib, shaders Phong/bump, cinematica y malla facial del villano
│   └── bda/           # Aplicacion Python: conexion/CRUD (db.py), 6 pipelines (analytics.py) y Streamlit (app.py)
├── scripts/
│   ├── init/          # Scripts automaticos de Docker: RBAC, validadores $jsonSchema, catalogo, mazos e indices
│   └── consultas_agregacion.js  # Pipelines nativos en mongosh y verificacion de indices con explain()
├── data/
│   ├── generar_partidas.py      # Generador de telemetria sintetica (600 partidas) basado en el catalogo real
│   └── muestra_partidas.json    # Muestra ligera de documentos de partidas con eventos embebidos
├── assets/            # Catalogo exportado (cartas.json, mazos.json), modelos .glb, shaders e iconos
├── doc/               # Documento tecnico final (PDF), diagramas y diccionario de datos
├── logs/              # Logs JSON generados automaticamente al terminar partidas en el motor C
├── compose.yaml       # Orquestacion de MongoDB con autenticacion y carga inicial
├── requirements.txt   # Dependencias de Python
├── sync_db.sh         # Sincronizacion de cartas y mazos desde MongoDB hacia assets/
└── .env.example       # Plantilla de variables de entorno y credenciales RBAC
```

---

## Requisitos previos

* **Docker y Docker Compose** (para MongoDB 7/8 con autenticacion activada)
* **Python 3.10+** (entorno virtual recomendado)
* **GCC y Raylib** (solo para compilar y ejecutar el cliente 3D en C)

---

## Instalacion y configuracion

### 1. Clonar el repositorio y configurar credenciales

```bash
git clone <URL_DEL_REPOSITORIO>
cd TCG
cp .env.example .env
```

### 2. Levantar MongoDB (RBAC, esquemas `$jsonSchema`, datos base e indices)

Al iniciar con el volumen vacio, Docker ejecuta automaticamente los scripts de `scripts/init/` en orden:
1. `01_seguridad_rbac.js`: crea `tcg_admin` (`readWrite`) y `tcg_analista` (`read`) sobre `tcg_db`.
2. `02_catalogo_y_mazos.js`: crea colecciones `cartas` (esquema polimorfico) y `mazos` (limite de 3 copias por carta) con 50 cartas y 6 arquetipos de 40 cartas.
3. `03_partidas_e_indices.js`: crea la coleccion `partidas` con validacion de eventos embebidos y 9 indices (simples, compuestos y multikey).

```bash
docker compose up -d
```

### 3. Preparar entorno Python y generar telemetria de prueba

```bash
python3 -m venv .venv
source .venv/bin/activate      # En Fish: source .venv/bin/activate.fish
pip install -r requirements.txt

# Genera 600 partidas sinteticas entre los 6 arquetipos y guarda muestra en data/
python data/generar_partidas.py
```

---

## Ejecucion

### Plataforma analitica y CRUD (Streamlit — Modulo BDA)

```bash
streamlit run src/bda/app.py
```

Credenciales configuradas por defecto (ver `.env.example`):

| Usuario | Contrasena | Rol en `tcg_db` | Acceso en la interfaz |
| :--- | :--- | :--- | :--- |
| `tcg_admin` | `AdminTcg2026!` | `readWrite` | Analitica completa, CRUD de cartas, Constructor de Mazos, Ingesta JSON y sincronizacion a `assets/` |
| `tcg_analista` | `AnalistaTcg2026!` | `read` | Solo consulta y analitica; cualquier escritura es bloqueada por MongoDB (codigo 13) |

### Consultas nativas en `mongosh` y verificacion de indices

```bash
docker exec -i tcg_mongo mongosh --quiet -u tcg_analista -p 'AnalistaTcg2026!' \
  --authenticationDatabase tcg_db < scripts/consultas_agregacion.js
```

### Cliente 3D del juego (C + Raylib)

Si modificaste cartas o mazos desde Streamlit, puedes sincronizar `assets/` con `./sync_db.sh` o desde el boton de la interfaz.

```bash
gcc src/core/MOTOR_TCG.c src/core/cargador_json.c src/core/cJSON.c \
    src/render/main_raylib.c src/render/mesa_render.c src/render/cinematica.c \
    src/render/villano.c src/render/structs.c \
    -o build/tcg -lraylib -lGL -lm -lpthread -ldl -lrt -lX11

./build/tcg
```

Controles principales en partida: clic izquierdo para jugar/atacar/mover, clic derecho para activar habilidades o cancelar, `ESPACIO` para avanzar fase, `P` pausa, `C` camara orbital y `V` inspeccion del villano. Al finalizar cada duelo se exporta automaticamente `logs/partida_<timestamp>.json`, listo para importarse en la pestana **Ingesta y Partidas** de Streamlit.

---

## Evidencias y pruebas clave

* **Seguridad RBAC:** intento de insercion con `tcg_analista` rechazado por el servidor con `MongoServerError: not authorized on tcg_db` (codigo 13).
* **Integridad documental (`$jsonSchema`):** rechazo automatico al guardar un mazo con mas de 3 copias de una carta o al crear cartas con campos fuera del subesquema de su tipo.
* **Rendimiento (`explain`):** uso verificado de `IXSCAN` sobre `idx_partidas_origen_turnos` en consultas filtradas de partidas.
* Las capturas comentadas, diagramas y diccionario de datos completo se encuentran en `doc/`.
