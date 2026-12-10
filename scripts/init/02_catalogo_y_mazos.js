db = db.getSiblingDB('tcg_db');

//Reiniciar solo catalogo y mazos (la coleccion partidas se mantiene intacta)
db.cartas.drop();
db.mazos.drop();

//Subesquema reutilizable para hechizos, ETB, LTB, activas y pasivas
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
        'matar_criatura',
        'curar_jugador',
        'ganar_mana',
        'buff_ataque',
        'buff_vida',
        'buff_stats',
        'dar_escudo',
        'empujar_back',
        'jalar_front',
        'retirar_aliado',
        'enroque_aliado',
        'avanzar_aliado',
        'dano_front_enemigo',
        'dano_tablero_enemigo',
        'buff_tablero_aliado',
        'escudo_front_aliado',
        'pasiva_buff_frente',
        'pasiva_escudo_frente'
      ]
    },
    objetivo: {
      enum: ['NINGUNO', 'CRIATURA_ENEMIGA', 'CRIATURA_ALIADA', 'CUALQUIER_CRIATURA']
    },
    valor: { bsonType: 'int', minimum: 0 }
  }
};

//1. Crear coleccion cartas con validacion polimorfica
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
                costo_activa: { bsonType: 'int', minimum: 0 },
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

//2. Poblar coleccion base de 50 cartas (El Conclave de las Cuatro Sendas)
db.cartas.insertMany([
  //==================== SENDA DEL FILO - CRIATURAS (1-22) ====================
  {
    _id: 1,
    nombre: 'Escudero del Umbral',
    costo: 1,
    textbox: 'Escudo 1. Sostiene la primera linea desde el inicio.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 2,
      generacion_escudo_base: 1,
      keywords: ['SHIELD']
    }
  },
  {
    _id: 2,
    nombre: 'Espiritu Emboscador',
    costo: 1,
    textbox: 'Flash. Entra por sorpresa para bloquear o rematar.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 1,
      generacion_escudo_base: 0,
      keywords: ['FLASH']
    }
  },
  {
    _id: 3,
    nombre: 'Centinela del Haz',
    costo: 1,
    textbox: 'Vigilance. Ataca sin agotarse.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 3,
      generacion_escudo_base: 0,
      keywords: ['VIGILANCE']
    }
  },
  {
    _id: 4,
    nombre: 'Explorador de la Grieta',
    costo: 1,
    textbox: 'Rush. Al entrar robas 1 carta.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 1,
      generacion_escudo_base: 0,
      keywords: ['RUSH'],
      ETB: { efecto: 'robar_cartas', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 5,
    nombre: 'Aprendiz del Bastion',
    costo: 2,
    textbox: 'Pasiva (Back): Al inicio de tu turno da +1 escudo al aliado frente a el.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 3,
      generacion_escudo_base: 0,
      keywords: [],
      pasiva: { efecto: 'pasiva_escudo_frente', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 6,
    nombre: 'Duelista del Filo',
    costo: 2,
    textbox: 'Rush. Puede atacar el mismo turno en que entra.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 3,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: ['RUSH']
    }
  },
  {
    _id: 7,
    nombre: 'Tirador Estelar',
    costo: 2,
    textbox: 'Flash. Al entrar hace 2 de dano a una criatura enemiga.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: ['FLASH'],
      ETB: { efecto: 'dano_criatura', objetivo: 'CRIATURA_ENEMIGA', valor: 2 }
    }
  },
  {
    _id: 8,
    nombre: 'Halcon de la Boveda',
    costo: 2,
    textbox: 'Flying. Ignora bloqueadores que no vuelen.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: ['FLYING']
    }
  },
  {
    _id: 9,
    nombre: 'Vibora de Obsidiana',
    costo: 2,
    textbox: 'Deathtouch. Cualquier dano a una criatura es letal.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: ['DEATHTOUCH']
    }
  },
  {
    _id: 10,
    nombre: 'Acolita de la Vigilia',
    costo: 2,
    textbox: 'Lifelink. Pasiva (Back): Al inicio de tu turno curas +1 HP.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 3,
      generacion_escudo_base: 0,
      keywords: ['LIFELINK'],
      pasiva: { efecto: 'curar_jugador', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 11,
    nombre: 'Portador del Prisma',
    costo: 2,
    textbox: 'Pasiva (Back): Al inicio de tu turno ganas +1 mana temporal.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: [],
      pasiva: { efecto: 'ganar_mana', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 12,
    nombre: 'Lancero de Vanguardia',
    costo: 3,
    textbox: 'Vigilance, Escudo 1. Domina su columna sin bajar la guardia.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 3,
      vida_base: 3,
      generacion_escudo_base: 1,
      keywords: ['VIGILANCE', 'SHIELD']
    }
  },
  {
    _id: 13,
    nombre: 'Capitan del Conclave',
    costo: 3,
    textbox: 'Pasiva (Back): Al inicio de tu turno da +1 ATK al aliado frente a el.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 4,
      generacion_escudo_base: 0,
      keywords: [],
      pasiva: { efecto: 'pasiva_buff_frente', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 14,
    nombre: 'Forjador de Filos',
    costo: 3,
    textbox: 'Activa (1 mana, agotar): Da +1/+1 a una criatura aliada.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 3,
      generacion_escudo_base: 0,
      costo_activa: 1,
      keywords: [],
      activa: { efecto: 'buff_stats', objetivo: 'CRIATURA_ALIADA', valor: 1 }
    }
  },
  {
    _id: 15,
    nombre: 'Gancho de la Guardia',
    costo: 3,
    textbox: 'Al entrar jala una criatura enemiga de Back a Front.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 3,
      vida_base: 3,
      generacion_escudo_base: 0,
      keywords: [],
      ETB: { efecto: 'jalar_front', objetivo: 'CRIATURA_ENEMIGA', valor: 0 }
    }
  },
  {
    _id: 16,
    nombre: 'Ariete del Juramento',
    costo: 3,
    textbox: 'Trample. El dano sobrante atraviesa hacia la retaguardia y el rival.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 4,
      vida_base: 2,
      generacion_escudo_base: 0,
      keywords: ['TRAMPLE']
    }
  },
  {
    _id: 17,
    nombre: 'Guardian del Relicario',
    costo: 3,
    textbox: 'Flash, Escudo 2. Entra en reaccion para frenar ataques pesados.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 2,
      vida_base: 4,
      generacion_escudo_base: 2,
      keywords: ['FLASH', 'SHIELD']
    }
  },
  {
    _id: 18,
    nombre: 'Sabio de la Retaguardia',
    costo: 3,
    textbox: 'Activa (2 mana, agotar): Robas 1 carta.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 1,
      vida_base: 3,
      generacion_escudo_base: 0,
      costo_activa: 2,
      keywords: [],
      activa: { efecto: 'robar_cartas', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 19,
    nombre: 'Valquiria del Alba',
    costo: 4,
    textbox: 'Flying, Lifelink. Ataca por aire y recupera tu voluntad.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 3,
      vida_base: 4,
      generacion_escudo_base: 0,
      keywords: ['FLYING', 'LIFELINK']
    }
  },
  {
    _id: 20,
    nombre: 'Verdugo del Marmol',
    costo: 4,
    textbox: 'Deathtouch, Trample. Solo necesita 1 punto para derribar bloqueadores.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 4,
      vida_base: 4,
      generacion_escudo_base: 0,
      keywords: ['DEATHTOUCH', 'TRAMPLE']
    }
  },
  {
    _id: 21,
    nombre: 'Alabardero Imperial',
    costo: 4,
    textbox: 'Vigilance, Escudo 1. Al entrar empuja una criatura enemiga de Front a Back.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 4,
      vida_base: 5,
      generacion_escudo_base: 1,
      keywords: ['VIGILANCE', 'SHIELD'],
      ETB: { efecto: 'empujar_back', objetivo: 'CRIATURA_ENEMIGA', valor: 0 }
    }
  },
  {
    _id: 22,
    nombre: 'Campeon de las Sendas',
    costo: 5,
    textbox: 'Rush, Trample, Escudo 2. Al entrar hace 2 de dano a toda la Front enemiga.',
    tipo: 'CRIATURA',
    datos: {
      ataque_base: 5,
      vida_base: 5,
      generacion_escudo_base: 2,
      keywords: ['RUSH', 'TRAMPLE', 'SHIELD'],
      ETB: { efecto: 'dano_front_enemigo', objetivo: 'NINGUNO', valor: 2 }
    }
  },

  //==================== SENDA CARMESI - HECHIZOS OFENSIVOS (23-32) ====================
  {
    _id: 23,
    nombre: 'Chispa Carmesi',
    costo: 1,
    textbox: 'Instantaneo. Hace 2 de dano directo al rival.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'dano_jugador', objetivo: 'NINGUNO', valor: 2 }
    }
  },
  {
    _id: 24,
    nombre: 'Rayo de Fervor',
    costo: 1,
    textbox: 'Instantaneo. Hace 2 de dano a una criatura enemiga.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'dano_criatura', objetivo: 'CRIATURA_ENEMIGA', valor: 2 }
    }
  },
  {
    _id: 25,
    nombre: 'Impacto Arrollador',
    costo: 2,
    textbox: 'Normal. Hace 2 de dano a una criatura enemiga y la empuja a Back.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'empujar_back', objetivo: 'CRIATURA_ENEMIGA', valor: 2 }
    }
  },
  {
    _id: 26,
    nombre: 'Lanza del Fervor',
    costo: 2,
    textbox: 'Instantaneo. Hace 4 de dano a una criatura enemiga.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'dano_criatura', objetivo: 'CRIATURA_ENEMIGA', valor: 4 }
    }
  },
  {
    _id: 27,
    nombre: 'Llama Directa',
    costo: 2,
    textbox: 'Normal. Hace 4 de dano directo al rival.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'dano_jugador', objetivo: 'NINGUNO', valor: 4 }
    }
  },
  {
    _id: 28,
    nombre: 'Ejecucion Real',
    costo: 3,
    textbox: 'Instantaneo. Destruye una criatura enemiga.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'matar_criatura', objetivo: 'CRIATURA_ENEMIGA', valor: 0 }
    }
  },
  {
    _id: 29,
    nombre: 'Barrido Incandescente',
    costo: 3,
    textbox: 'Normal. Hace 2 de dano a todas las criaturas enemigas en Front.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'dano_front_enemigo', objetivo: 'NINGUNO', valor: 2 }
    }
  },
  {
    _id: 30,
    nombre: 'Caza en la Sombra',
    costo: 3,
    textbox: 'Instantaneo. Jala a Front una criatura enemiga y le hace 3 de dano.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'jalar_front', objetivo: 'CRIATURA_ENEMIGA', valor: 3 }
    }
  },
  {
    _id: 31,
    nombre: 'Danza de Cintas',
    costo: 3,
    textbox: 'Instantaneo. Hace 5 de dano directo al rival.',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'dano_jugador', objetivo: 'NINGUNO', valor: 5 }
    }
  },
  {
    _id: 32,
    nombre: 'Tormenta Carmesi',
    costo: 4,
    textbox: 'Normal. Hace 2 de dano a todas las criaturas enemigas (Front y Back).',
    tipo: 'HECHIZO_OFENSIVO',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'dano_tablero_enemigo', objetivo: 'NINGUNO', valor: 2 }
    }
  },

  //==================== SENDA DEL ETER - HECHIZOS DE UTILIDAD (33-42) ====================
  {
    _id: 33,
    nombre: 'Paso del Velo',
    costo: 1,
    textbox: 'Instantaneo. Enroca un aliado entre Front y Back en su columna y le da +1 escudo.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'enroque_aliado', objetivo: 'CRIATURA_ALIADA', valor: 1 }
    }
  },
  {
    _id: 34,
    nombre: 'Escudo del Alba',
    costo: 1,
    textbox: 'Instantaneo. Otorga +3 de escudo a una criatura aliada.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'dar_escudo', objetivo: 'CRIATURA_ALIADA', valor: 3 }
    }
  },
  {
    _id: 35,
    nombre: 'Brio del Filo',
    costo: 1,
    textbox: 'Instantaneo. Da +2 ATK a una criatura aliada.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'buff_ataque', objetivo: 'CRIATURA_ALIADA', valor: 2 }
    }
  },
  {
    _id: 36,
    nombre: 'Vigor del Eter',
    costo: 1,
    textbox: 'Instantaneo. Da +3 HP a una criatura aliada.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'buff_vida', objetivo: 'CRIATURA_ALIADA', valor: 3 }
    }
  },
  {
    _id: 37,
    nombre: 'Retirada Tactica',
    costo: 1,
    textbox: 'Instantaneo. Repliega un aliado de Front a Back y curas +2 HP.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'retirar_aliado', objetivo: 'CRIATURA_ALIADA', valor: 2 }
    }
  },
  {
    _id: 38,
    nombre: 'Pulso de Claridad',
    costo: 2,
    textbox: 'Instantaneo. Robas 2 cartas.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'robar_cartas', objetivo: 'NINGUNO', valor: 2 }
    }
  },
  {
    _id: 39,
    nombre: 'Acometida Eterea',
    costo: 2,
    textbox: 'Normal. Avanza un aliado de Back a Front, lo endereza y le da +2 ATK.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'avanzar_aliado', objetivo: 'CRIATURA_ALIADA', valor: 2 }
    }
  },
  {
    _id: 40,
    nombre: 'Bendicion del Unicornio',
    costo: 2,
    textbox: 'Normal. Da +2/+2 a una criatura aliada.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'buff_stats', objetivo: 'CRIATURA_ALIADA', valor: 2 }
    }
  },
  {
    _id: 41,
    nombre: 'Aliento Celeste',
    costo: 2,
    textbox: 'Instantaneo. Curas +5 HP a tu jugador.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: true,
      accion: { efecto: 'curar_jugador', objetivo: 'NINGUNO', valor: 5 }
    }
  },
  {
    _id: 42,
    nombre: 'Manto del Conclave',
    costo: 3,
    textbox: 'Normal. Todas tus criaturas en campo ganan +1/+1.',
    tipo: 'HECHIZO_UTILIDAD',
    datos: {
      es_instantaneo: false,
      accion: { efecto: 'buff_tablero_aliado', objetivo: 'NINGUNO', valor: 1 }
    }
  },

  //==================== SENDA DEL TELAR - ARTEFACTOS (43-50) ====================
  {
    _id: 43,
    nombre: 'Trampa de Espinas',
    costo: 2,
    textbox: 'Flash. ETB: 2 dano a criatura enemiga. Activa (2): 1 dano a criatura enemiga.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 2,
      flash: true,
      ETB: { efecto: 'dano_criatura', objetivo: 'CRIATURA_ENEMIGA', valor: 2 },
      activa: { efecto: 'dano_criatura', objetivo: 'CRIATURA_ENEMIGA', valor: 1 }
    }
  },
  {
    _id: 44,
    nombre: 'Hilo del Destino',
    costo: 2,
    textbox: 'Flash. ETB: Jala a Front una criatura enemiga. Activa (2): Robas 1 carta.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 2,
      flash: true,
      ETB: { efecto: 'jalar_front', objetivo: 'CRIATURA_ENEMIGA', valor: 0 },
      activa: { efecto: 'robar_cartas', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 45,
    nombre: 'Caliz del Eter',
    costo: 2,
    textbox: 'Pasiva: Al inicio de tu turno curas +2 HP.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 0,
      flash: false,
      pasiva: { efecto: 'curar_jugador', objetivo: 'NINGUNO', valor: 2 }
    }
  },
  {
    _id: 46,
    nombre: 'Telar de Mana',
    costo: 2,
    textbox: 'Pasiva: Al inicio de tu turno ganas +1 mana adicional.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 0,
      flash: false,
      pasiva: { efecto: 'ganar_mana', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 47,
    nombre: 'Estandarte del Filo',
    costo: 2,
    textbox: 'Activa (1 mana): Da +1/+1 a una criatura aliada.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 1,
      flash: false,
      activa: { efecto: 'buff_stats', objetivo: 'CRIATURA_ALIADA', valor: 1 }
    }
  },
  {
    _id: 48,
    nombre: 'Espejo del Alba',
    costo: 2,
    textbox: 'Flash. ETB: +2 escudo a toda tu Front. Activa (1): +2 escudo a un aliado.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 1,
      flash: true,
      ETB: { efecto: 'escudo_front_aliado', objetivo: 'NINGUNO', valor: 2 },
      activa: { efecto: 'dar_escudo', objetivo: 'CRIATURA_ALIADA', valor: 2 }
    }
  },
  {
    _id: 49,
    nombre: 'Reloj de la Grieta',
    costo: 3,
    textbox: 'Pasiva: Al inicio de tu turno robas 1 carta adicional.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 0,
      flash: false,
      pasiva: { efecto: 'robar_cartas', objetivo: 'NINGUNO', valor: 1 }
    }
  },
  {
    _id: 50,
    nombre: 'Sello del Arbitro',
    costo: 3,
    textbox: 'Activa (2 mana): 2 dano al rival. LTB (al reemplazarse): 3 dano al rival.',
    tipo: 'ARTEFACTO',
    datos: {
      costo_activa: 2,
      flash: false,
      activa: { efecto: 'dano_jugador', objetivo: 'NINGUNO', valor: 2 },
      LTB: { efecto: 'dano_jugador', objetivo: 'NINGUNO', valor: 3 }
    }
  }
]);

//3. Crear coleccion mazos con validacion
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
              cantidad: { bsonType: 'int', minimum: 1, maximum: 3 }
            }
          }
        }
      }
    }
  }
});

//4. Poblar 2 mazos preconstruidos de 40 cartas (cubren los 50 IDs del catalogo)
db.mazos.insertMany([
  {
    _id: 1,
    nombre: 'Vanguardia Carmesi',
    descripcion: 'Mazo agresivo de Senda del Filo y Senda Carmesi con presion frontal y dano directo.',
    composicion: [
      { carta_id: 1, cantidad: 2 },
      { carta_id: 2, cantidad: 2 },
      { carta_id: 4, cantidad: 2 },
      { carta_id: 6, cantidad: 3 },
      { carta_id: 7, cantidad: 2 },
      { carta_id: 8, cantidad: 2 },
      { carta_id: 11, cantidad: 2 },
      { carta_id: 12, cantidad: 2 },
      { carta_id: 13, cantidad: 2 },
      { carta_id: 15, cantidad: 1 },
      { carta_id: 16, cantidad: 2 },
      { carta_id: 20, cantidad: 1 },
      { carta_id: 22, cantidad: 1 },
      { carta_id: 23, cantidad: 2 },
      { carta_id: 24, cantidad: 2 },
      { carta_id: 25, cantidad: 1 },
      { carta_id: 26, cantidad: 1 },
      { carta_id: 27, cantidad: 1 },
      { carta_id: 28, cantidad: 1 },
      { carta_id: 29, cantidad: 1 },
      { carta_id: 31, cantidad: 1 },
      { carta_id: 35, cantidad: 1 },
      { carta_id: 38, cantidad: 1 },
      { carta_id: 39, cantidad: 1 },
      { carta_id: 43, cantidad: 1 },
      { carta_id: 47, cantidad: 1 },
      { carta_id: 50, cantidad: 1 }
    ]
  },
  {
    _id: 2,
    nombre: 'Bastion del Eter',
    descripcion: 'Mazo tactico de Senda del Eter y Senda del Telar enfocado en retaguardia, escudos y artefactos.',
    composicion: [
      { carta_id: 1, cantidad: 2 },
      { carta_id: 3, cantidad: 2 },
      { carta_id: 5, cantidad: 2 },
      { carta_id: 7, cantidad: 2 },
      { carta_id: 9, cantidad: 2 },
      { carta_id: 10, cantidad: 2 },
      { carta_id: 14, cantidad: 2 },
      { carta_id: 17, cantidad: 2 },
      { carta_id: 18, cantidad: 2 },
      { carta_id: 19, cantidad: 1 },
      { carta_id: 21, cantidad: 1 },
      { carta_id: 24, cantidad: 2 },
      { carta_id: 28, cantidad: 2 },
      { carta_id: 30, cantidad: 1 },
      { carta_id: 32, cantidad: 1 },
      { carta_id: 33, cantidad: 1 },
      { carta_id: 34, cantidad: 1 },
      { carta_id: 36, cantidad: 1 },
      { carta_id: 37, cantidad: 1 },
      { carta_id: 38, cantidad: 2 },
      { carta_id: 40, cantidad: 1 },
      { carta_id: 41, cantidad: 1 },
      { carta_id: 42, cantidad: 1 },
      { carta_id: 44, cantidad: 1 },
      { carta_id: 45, cantidad: 1 },
      { carta_id: 46, cantidad: 1 },
      { carta_id: 48, cantidad: 1 },
      { carta_id: 49, cantidad: 1 }
    ]
  },
  {
    _id: 3,
    nombre: 'Emboscada Flash',
    descripcion: 'Mazo tempo reactivo centrado en cartas Flash, instantaneos y control de la pila LIFO.',
    composicion: [
      { carta_id: 2, cantidad: 3 },
      { carta_id: 7, cantidad: 3 },
      { carta_id: 8, cantidad: 2 },
      { carta_id: 17, cantidad: 3 },
      { carta_id: 19, cantidad: 2 },
      { carta_id: 23, cantidad: 3 },
      { carta_id: 24, cantidad: 3 },
      { carta_id: 26, cantidad: 2 },
      { carta_id: 28, cantidad: 2 },
      { carta_id: 30, cantidad: 2 },
      { carta_id: 33, cantidad: 2 },
      { carta_id: 34, cantidad: 2 },
      { carta_id: 35, cantidad: 2 },
      { carta_id: 38, cantidad: 3 },
      { carta_id: 43, cantidad: 2 },
      { carta_id: 44, cantidad: 2 },
      { carta_id: 48, cantidad: 2 }
    ]
  },
  {
    _id: 4,
    nombre: 'Telar del Arbitro',
    descripcion: 'Mazo de control y rampa basado en artefactos pasivos, limpieza de mesa y triggers LTB.',
    composicion: [
      { carta_id: 1, cantidad: 2 },
      { carta_id: 3, cantidad: 2 },
      { carta_id: 10, cantidad: 2 },
      { carta_id: 11, cantidad: 3 },
      { carta_id: 14, cantidad: 2 },
      { carta_id: 18, cantidad: 3 },
      { carta_id: 21, cantidad: 2 },
      { carta_id: 22, cantidad: 2 },
      { carta_id: 28, cantidad: 2 },
      { carta_id: 29, cantidad: 2 },
      { carta_id: 32, cantidad: 2 },
      { carta_id: 38, cantidad: 2 },
      { carta_id: 41, cantidad: 2 },
      { carta_id: 43, cantidad: 2 },
      { carta_id: 45, cantidad: 2 },
      { carta_id: 46, cantidad: 2 },
      { carta_id: 47, cantidad: 1 },
      { carta_id: 48, cantidad: 1 },
      { carta_id: 49, cantidad: 2 },
      { carta_id: 50, cantidad: 2 }
    ]
  },
  {
    _id: 5,
    nombre: 'Falange de Acero',
    descripcion: 'Mazo midrange de formacion tactica que potencia la primera linea desde la retaguardia.',
    composicion: [
      { carta_id: 1, cantidad: 3 },
      { carta_id: 3, cantidad: 2 },
      { carta_id: 5, cantidad: 3 },
      { carta_id: 6, cantidad: 2 },
      { carta_id: 12, cantidad: 3 },
      { carta_id: 13, cantidad: 3 },
      { carta_id: 14, cantidad: 2 },
      { carta_id: 16, cantidad: 2 },
      { carta_id: 20, cantidad: 2 },
      { carta_id: 21, cantidad: 2 },
      { carta_id: 22, cantidad: 2 },
      { carta_id: 25, cantidad: 2 },
      { carta_id: 34, cantidad: 2 },
      { carta_id: 36, cantidad: 2 },
      { carta_id: 39, cantidad: 2 },
      { carta_id: 40, cantidad: 2 },
      { carta_id: 42, cantidad: 2 },
      { carta_id: 47, cantidad: 2 }
    ]
  },
  {
    _id: 6,
    nombre: 'Furia Carmesi',
    descripcion: 'Mazo burn de ritmo acelerado con criaturas evasivas, Rush y hechizos de dano directo.',
    composicion: [
      { carta_id: 2, cantidad: 2 },
      { carta_id: 4, cantidad: 3 },
      { carta_id: 6, cantidad: 3 },
      { carta_id: 8, cantidad: 3 },
      { carta_id: 9, cantidad: 2 },
      { carta_id: 15, cantidad: 2 },
      { carta_id: 16, cantidad: 2 },
      { carta_id: 19, cantidad: 2 },
      { carta_id: 23, cantidad: 3 },
      { carta_id: 24, cantidad: 3 },
      { carta_id: 26, cantidad: 2 },
      { carta_id: 27, cantidad: 3 },
      { carta_id: 31, cantidad: 3 },
      { carta_id: 35, cantidad: 2 },
      { carta_id: 38, cantidad: 2 },
      { carta_id: 50, cantidad: 3 }
    ]
  }
]);