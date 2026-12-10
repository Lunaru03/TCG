#!/usr/bin/env bash
set -e
mkdir -p build
gcc src/core/MOTOR_TCG.c src/core/cargador_json.c src/core/cJSON.c \
    src/render/main_raylib.c src/render/mesa_render.c src/render/cinematica.c \
    src/render/villano.c src/render/structs.c \
    -o build/tcg -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
echo "Compilacion exitosa: ./build/tcg"
