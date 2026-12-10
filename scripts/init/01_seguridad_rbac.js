//Creacion de usuarios y control de acceso basado en roles (RBAC) sobre tcg_db
const dbTcg = db.getSiblingDB('tcg_db');

const adminUser = process.env.MONGO_ADMIN_USER || 'tcg_admin';
const adminPass = process.env.MONGO_ADMIN_PASS || 'AdminTcg2026!';
const analistaUser = process.env.MONGO_ANALISTA_USER || 'tcg_analista';
const analistaPass = process.env.MONGO_ANALISTA_PASS || 'AnalistaTcg2026!';

dbTcg.createUser({
  user: adminUser,
  pwd: adminPass,
  roles: [{ role: 'readWrite', db: 'tcg_db' }]
});

dbTcg.createUser({
  user: analistaUser,
  pwd: analistaPass,
  roles: [{ role: 'read', db: 'tcg_db' }]
});

print('RBAC configurado: tcg_admin (readWrite) y tcg_analista (read)');