'use strict';
// Entry for esbuild ¡ú Cocos-compatible CommonJS (module.exports only, no export).
// minimal has no Root — need light (or full) for Root.fromJSON + lookupType
const protobuf = require('protobufjs/dist/light/protobuf.js');
module.exports = protobuf;
