#!/usr/bin/env node
// Verifies that API.md documents every function registered in the C++ binding tables.
// Usage: node tools/check_api_coverage.js .
//
// Registration sources in 0.3.0:
//   kTechnoMethods       -> Techno userdata methods
//   kHouseMethods        -> House userdata methods
//   kProductionFunctions -> AI namespace
//   lua_newtable + lua_pushcfunction/lua_setfield + lua_setglobal
//                        -> House, World, Input, Engine, Game namespaces

const fs = require('fs');
const path = require('path');

const root = process.argv[2] || '.';
const read = (p) => fs.readFileSync(path.join(root, p), 'utf8');

function tableNames(src, tableName) {
  const start = src.indexOf(`const luaL_Reg ${tableName}[]`);
  if (start < 0) throw new Error(`table ${tableName} not found`);
  const end = src.indexOf('};', start);
  const block = src.slice(start, end);
  return [...block.matchAll(/\{\s*"([^"]+)"/g)].map((m) => m[1]);
}

function globalBlockNames(src, globalName) {
  const marker = `lua_setglobal(L, "${globalName}")`;
  const idx = src.lastIndexOf(marker);
  if (idx < 0) return [];
  const start = src.lastIndexOf('lua_newtable(L)', idx);
  if (start < 0) return [];
  const block = src.slice(start, idx);
  return [...block.matchAll(
    /lua_pushcfunction\(L,\s*\w+\);\s*lua_setfield\(L,\s*-2,\s*"([^"]+)"\);/g
  )].map((m) => m[1]);
}

function documented(src, re) {
  const out = new Set();
  let m;
  while ((m = re.exec(src))) out.add(m[1]);
  return out;
}

const api = read('API.md');
const techno = read('src/bindings_techno.cpp');
const house = read('src/bindings_house.cpp');
const production = read('src/bindings_production.cpp');
const engine = read('src/lua_engine.cpp');

const actual = {
  Techno: tableNames(techno, 'kTechnoMethods'),
  'House method': tableNames(house, 'kHouseMethods'),
  'House namespace': globalBlockNames(house, 'House'),
  World: globalBlockNames(techno, 'World'),
  Input: globalBlockNames(techno, 'Input'),
  Engine: globalBlockNames(engine, 'Engine'),
  Game: globalBlockNames(engine, 'Game'),
  AI: tableNames(production, 'kProductionFunctions'),
};

const doc = {
  Techno: documented(api, /\bunit:([A-Za-z_]\w*)\(/g),
  'House method': documented(api, /\bhouse:([A-Za-z_]\w*)\(/g),
  'House namespace': documented(api, /\bHouse\.([A-Za-z_]\w*)\(/g),
  World: documented(api, /\bWorld\.([A-Za-z_]\w*)\(/g),
  Input: documented(api, /\bInput\.([A-Za-z_]\w*)\(/g),
  Engine: documented(api, /\bEngine\.([A-Za-z_]\w*)\(/g),
  Game: documented(api, /\bGame\.([A-Za-z_]\w*)\(/g),
  AI: documented(api, /\bAI\.([A-Za-z_]\w*)\(/g),
};

const ignore = new Set(['__SmartAILose']); // internal surrender bridge
let failed = false;

for (const ns of Object.keys(actual)) {
  const registered = actual[ns].filter((n) => !ignore.has(n));
  const names = doc[ns] || new Set();
  const matched = registered.filter((n) => names.has(n)).length;
  const missingDocs = registered.filter((n) => !names.has(n));
  const missingImpl = [...names].filter((n) => !registered.includes(n));
  const status = missingDocs.length === 0 && missingImpl.length === 0 ? 'OK' : 'FAIL';

  console.log(`${ns.padEnd(16)} ${matched}/${registered.length}  ${status}`);
  if (missingDocs.length) {
    failed = true;
    console.log('  registered but not documented: ' + missingDocs.join(', '));
  }
  if (missingImpl.length) {
    failed = true;
    console.log('  documented but not registered: ' + missingImpl.join(', '));
  }
}

console.log('\nNote: Engine.version is a documented field, not a function;');
console.log('      Engine.__SmartAILose is internal and ignored.');

if (failed) {
  console.error('\nAPI coverage mismatch.');
  process.exit(1);
}
console.log('\nOK: API.md matches the 0.3.0 registration tables.');
