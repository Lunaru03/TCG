use('tcg_db');

// Reiniciar solo catalogo y mazos (la coleccion partidas se mantiene intacta)
db.cartas.drop();
db.mazos.drop();

// Subesquema reutilizable para hechizos, ETB, LTB, activas y pasivas
const efectoSchema = {
  bsonType: 'object',
  required: ['efecto', 'objetivo', 'valor'],
  additionalProperties: false,
  properties: {
    efecto: {
      enum: [
        'robar_cartas',
        'dano_jugador',
        'dano_criatura',
        'matar_criatura'
      ]
    },
    objetivo: {
      enum: ['NINGUNO', 'CRIATURA_ENEMIGA', 'CRIATURA_ALIADA', 'CUALQUIER_CRIATURA']
    },
    valor: { bsonType: 'int', minimum: 0 }
  }
};

// 1. Crear coleccion cartas con validacion polimorfica
db.createCollection('cartas', {
  validator: {
    $jsonSchema: {
      bsonType: 'object',
      required: ['_id', 'nombre', 'costo', 'textbox', 'tipo', 'datos'],
      properties: {
        _id: { bsonType: 'int', minimum: 1 },
        nombre: { bsonType: 'string', minLength: 1 },
        costo: { bsonType: 'int', minimum: 0 },
        textbox: { bsonType: 'string' },
        tipo: {
          enum: ['CRIATURA', 'HECHIZO_OFENSIVO', 'HECHIZO_UTILIDAD', 'ARTEFACTO']
        },
        datos: { bsonType: 'object' }
      },
      oneOf: [
        {
          properties: {
            tipo: { enum: ['CRIATURA'] },
            datos: {
              bsonType: 'object',
              required: ['ataque_base', 'vida_base', 'generacion_escudo_base', 'keywords'],
              properties: {
                ataque_base: { bsonType: 'int', minimum: 0 },
                vida_base: { bsonType: 'int', minimum: 1 },
                generacion_escudo_base: { bsonType: 'int', minimum: 0 },
                keywords: {
                  bsonType: 'array',
                  uniqueItems: true,
                  items: {
                    enum: ['RUSH', 'VIGILANCE', 'LIFELINK', 'DEATHTOUCH', 'TRAMPLE', 'FLYING', 'FLASH', 'SHIELD']
                  }
                },
                ETB: efectoSchema,
                LTB: efectoSchema,
                activa: efectoSchema,
                pasiva: efectoSchema
              }
            }
          }
        },
        {
          properties: {
            tipo: { enum: ['HECHIZO_OFENSIVO', 'HECHIZO_UTILIDAD'] },
            datos: {
              bsonType: 'object',
              required: ['es_instantaneo', 'accion'],
              properties: {
                es_instantaneo: { bsonType: 'bool' },
                accion: efectoSchema
              }
            }
          }
        },
        {
          properties: {
            tipo: { enum: ['ARTEFACTO'] },
            datos: {
              bsonType: 'object',
              required: ['costo_activa', 'flash'],
              properties: {
                costo_activa: { bsonType: 'int', minimum: 0 },
                flash: { bsonType: 'bool' },
                ETB: efectoSchema,
                LTB: efectoSchema,
                activa: efectoSchema,
                pasiva: efectoSchema
              }
            }
          }
        }
      ]
    }
  }
});

// 2. Poblar catalogo inicial (IDs 1-10 coinciden con tu partida importada)
db.cartas.insertMany([
  {
    _id: 1,
    nombre: 'Duende',
    costo: 2,
    textbox: 'Un duende',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: []
    }
  },
  {
    _id: 2,
    nombre: 'Perro Guardian',
    costo: 2,
    textbox: 'Un perro guardian leal y protector.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: []
    }
  },
  {
    _id: 3,
    nombre: 'Espiritu Emboscador',
    costo: 1,
    textbox: 'Entra con Flash; 1 HP para probar choque/rebote.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 1,
      generacion_escudo_base: 0,
      keywords: ['FLASH']
    }
  },
  {
    _id: 4,
    nombre: 'Tirador Relampago',
    costo: 2,
    textbox: 'Flash. Al entrar hace 2 de dano a una criatura enemiga.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: ['FLASH'],
      ETB: {
        efecto: 'dano_criatura',
        objetivo: 'CRIATURA_ENEMIGA',
        valor: 2
      }
    }
  },
  {
    _id: 5,
    nombre: 'Rayo Rapido',
    costo: 1,
    textbox: 'Instantaneo. Hace 3 de dano a una criatura enemiga.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: {
        efecto: 'dano_criatura',
        objetivo: 'CRIATURA_ENEMIGA',
        valor: 3
      }
    }
  },
  {
    _id: 6,
    nombre: 'Ejecucion Subita',
    costo: 2,
    textbox: 'Instantaneo. Destruye una criatura enemiga.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: {
        efecto: 'matar_criatura',
        objetivo: 'CRIATURA_ENEMIGA',
        valor: 0
      }
    }
  },
  {
    _id: 7,
    nombre: 'Chispa al Rostro',
    costo: 1,
    textbox: 'Instantaneo. Hace 3 de dano directo al rival.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: {
        efecto: 'dano_jugador',
        objetivo: 'NINGUNO',
        valor: 3
      }
    }
  },
  {
    _id: 8,
    nombre: 'Inspiracion Relampago',
    costo: 1,
    textbox: 'Instantaneo. Roba 2 cartas.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: {
        efecto: 'robar_cartas',
        objetivo: 'NINGUNO',
        valor: 2
      }
    }
  },
  {
    _id: 9,
    nombre: 'Ogro ',
    costo: 4,
    textbox: 'Trample. Un ogro muy temible.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 4,
      vida_base: 4,
      generacion_escudo_base: 0,
      keywords: ['TRAMPLE']
    }
  },
  {
    _id: 10,
    nombre: 'Trampa de Espinas',
    costo: 1,
    textbox: 'Flash. Al entrar hace 2 de dano a una criatura enemiga.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 0,
      flash: true,
      ETB: {
        efecto: 'dano_criatura',
        objetivo: 'CRIATURA_ENEMIGA',
        valor: 2
      }
    }
  }
]);

// 3. Crear coleccion mazos con validacion
db.createCollection('mazos', {
  validator: {
    $jsonSchema: {
      bsonType: 'object',
      required: ['_id', 'nombre', 'descripcion', 'composicion'],
      properties: {
        _id: { bsonType: 'int', minimum: 1 },
        nombre: { bsonType: 'string', minLength: 1 },
        descripcion: { bsonType: 'string' },
        composicion: {
          bsonType: 'array',
          minItems: 1,
          items: {
            bsonType: 'object',
            required: ['carta_id', 'cantidad'],
            properties: {
              carta_id: { bsonType: 'int', minimum: 1 },
              cantidad: { bsonType: 'int', minimum: 1 }
            }
          }
        }
      }
    }
  }
});

// 4. Poblar 2 mazos base (30 cartas cada uno)
db.mazos.insertMany([
  {
    _id: 1,
    nombre: 'Tempestad Flash',
    descripcion: 'Mazo agresivo enfocado en Flash y dano directo.',
    composicion: [
      { carta_id: 1, cantidad: 3 },
      { carta_id: 3, cantidad: 3 },
      { carta_id: 4, cantidad: 4 },
      { carta_id: 5, cantidad: 4 },
      { carta_id: 6, cantidad: 4 },
      { carta_id: 7, cantidad: 4 },
      { carta_id: 8, cantidad: 4 },
      { carta_id: 10, cantidad: 4 }
    ]
  },
  {
    _id: 2,
    nombre: 'Control y Desgaste',
    descripcion: 'Mazo de respuestas en pila y eliminacion de mesa.',
    composicion: [
      { carta_id: 1, cantidad: 4 },
      { carta_id: 2, cantidad: 4 },
      { carta_id: 4, cantidad: 4 },
      { carta_id: 5, cantidad: 4 },
      { carta_id: 6, cantidad: 4 },
      { carta_id: 8, cantidad: 4 },
      { carta_id: 9, cantidad: 2 },
      { carta_id: 10, cantidad: 4 }
    ]
  }
]);

