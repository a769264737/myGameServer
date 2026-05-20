const path = require("path");
const net = require("net");
const http = require("http");
const fs = require("fs");
const WebSocket = require("ws");
const protobuf = require("protobufjs");

const WS_PORT = Number(process.env.WS_PORT || 5001);
const TCP_HOST = process.env.TCP_HOST || "127.0.0.1";
const TCP_PORT = Number(process.env.TCP_PORT || 5000);
const MAP_CONFIG_PATH = path.resolve(__dirname, "../../configs/map_10x10.json");
const TESTER_HTML_PATH = path.resolve(__dirname, "../frame_sync_tester.html");

const MSG_HEARTBEAT_REQ = 1;
const MSG_HEARTBEAT_RSP = 2;
const MSG_FRAME_INPUT_REQ = 3;
const MSG_FRAME_UPDATE_NTF = 4;
const MSG_LOGIN_REQ = 10;
const MSG_LOGIN_RSP = 11;
const MSG_LOBBY_STATE_NTF = 12;
const MSG_SET_NAME_REQ = 13;
const MSG_SET_NAME_RSP = 14;
const MSG_RESET_PLAYER_REQ = 15;
const MSG_RESET_PLAYER_RSP = 16;
const MSG_BATTLE_MOVE_REQ = 17;
const MSG_BATTLE_START_NTF = 18;
const MSG_BATTLE_RESOLVE_NTF = 19;
const MSG_BATTLE_END_NTF = 20;
const MSG_BATTLE_EVENT_NTF = 21;

const protoPath = path.resolve(__dirname, "../../proto/messages.proto");
const root = protobuf.loadSync(protoPath);
const Envelope = root.lookupType("mmo.net.Envelope");
const HeartbeatReq = root.lookupType("mmo.net.HeartbeatReq");
const HeartbeatRsp = root.lookupType("mmo.net.HeartbeatRsp");
const FrameInputReq = root.lookupType("mmo.net.FrameInputReq");
const FrameUpdateNtf = root.lookupType("mmo.net.FrameUpdateNtf");
const LoginReq = root.lookupType("mmo.net.LoginReq");
const LoginRsp = root.lookupType("mmo.net.LoginRsp");
const LobbyStateNtf = root.lookupType("mmo.net.LobbyStateNtf");
const SetNameReq = root.lookupType("mmo.net.SetNameReq");
const SetNameRsp = root.lookupType("mmo.net.SetNameRsp");
const ResetPlayerReq = root.lookupType("mmo.net.ResetPlayerReq");
const ResetPlayerRsp = root.lookupType("mmo.net.ResetPlayerRsp");
const BattleMoveReq = root.lookupType("mmo.net.BattleMoveReq");
const BattleStartNtf = root.lookupType("mmo.net.BattleStartNtf");
const BattleResolveNtf = root.lookupType("mmo.net.BattleResolveNtf");
const BattleEndNtf = root.lookupType("mmo.net.BattleEndNtf");
const BattleEventNtf = root.lookupType("mmo.net.BattleEventNtf");

function normalizeIp(ip) {
  if (!ip) {
    return "unknown";
  }
  // ws often exposes IPv4 as ::ffff:x.x.x.x on dual-stack.
  if (ip.startsWith("::ffff:")) {
    return ip.slice("::ffff:".length);
  }
  if (ip === "::1") {
    return "127.0.0.1";
  }
  return ip;
}

/** Protobuf uint64 -> JSON string (avoid JS Number precision loss). */
function u64ToJson(v) {
  if (v == null || v === undefined) {
    return "0";
  }
  if (typeof v === "string") {
    return v;
  }
  if (typeof v === "number") {
    return String(v);
  }
  if (typeof v === "object" && typeof v.toString === "function") {
    return v.toString();
  }
  return String(v);
}

function resolveClientIp(req) {
  const xff = req.headers["x-forwarded-for"];
  if (xff && typeof xff === "string") {
    const firstHop = xff.split(",")[0].trim();
    if (firstHop) {
      return normalizeIp(firstHop);
    }
  }
  const xRealIp = req.headers["x-real-ip"];
  if (xRealIp && typeof xRealIp === "string") {
    return normalizeIp(xRealIp.trim());
  }
  return normalizeIp(req.socket && req.socket.remoteAddress);
}

function encodePacket(buffer) {
  const header = Buffer.allocUnsafe(4);
  header.writeUInt32BE(buffer.length, 0);
  return Buffer.concat([header, buffer]);
}

function decodePackets(state, chunk) {
  state.buffer = Buffer.concat([state.buffer, chunk]);
  const packets = [];
  while (state.buffer.length >= 4) {
    const bodyLen = state.buffer.readUInt32BE(0);
    if (bodyLen > 8 * 1024 * 1024) {
      throw new Error("packet too large");
    }
    if (state.buffer.length < 4 + bodyLen) {
      break;
    }
    packets.push(state.buffer.subarray(4, 4 + bodyLen));
    state.buffer = state.buffer.subarray(4 + bodyLen);
  }
  return packets;
}

function toWsJson(envelope) {
  if (envelope.msgId === MSG_HEARTBEAT_RSP) {
    const msg = HeartbeatRsp.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "HeartbeatRsp",
      server_time_ms: Number(msg.serverTimeMs || 0),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_FRAME_UPDATE_NTF) {
    const msg = FrameUpdateNtf.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "FrameUpdateNtf",
      frame_id: Number(msg.frameId || 0),
      inputs: (msg.inputs || []).map((it) => ({
        player_id: u64ToJson(it.playerId),
        input_bits: Number(it.inputBits || 0)
      })),
      players: (msg.players || []).map((it) => ({
        user_id: u64ToJson(it.userId),
        x: Number(it.x || 0),
        y: Number(it.y || 0),
        floor: Number(it.floor || 1),
        name: String(it.name || ""),
        hp: Number(it.hp || 0),
        atk: Number(it.atk || 0),
        def: Number(it.def || 0),
        level: Number(it.level || 0),
        exp: Number(it.exp || 0),
        move_time_limit_ms: Number(it.moveTimeLimitMs || 0),
        has_key: Boolean(it.hasKey)
      })),
      map_objects: (msg.mapObjects || []).map((it) => ({
        x: Number(it.x || 0),
        y: Number(it.y || 0),
        floor: Number(it.floor || 1),
        type: String(it.type || ""),
        monster_name: String(it.monsterName || ""),
        monster_hp: Number(it.monsterHp || 0),
        monster_atk: Number(it.monsterAtk || 0),
        monster_def: Number(it.monsterDef || 0),
        monster_level: Number(it.monsterLevel || 0),
        monster_exp: Number(it.monsterExp || 0)
      })),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_LOGIN_RSP) {
    const msg = LoginRsp.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "LoginRsp",
      ok: Boolean(msg.ok),
      reason: msg.reason || "",
      user_id: u64ToJson(msg.userId),
      is_new_user: Boolean(msg.isNewUser),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_LOBBY_STATE_NTF) {
    const msg = LobbyStateNtf.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "LobbyStateNtf",
      online_player_ids: (msg.onlinePlayerIds || []).map((id) => u64ToJson(id)),
      online_count: Number(msg.onlineCount || 0),
      players: (msg.players || []).map((it) => ({
        user_id: u64ToJson(it.userId),
        x: Number(it.x || 0),
        y: Number(it.y || 0),
        floor: Number(it.floor || 1),
        name: String(it.name || ""),
        hp: Number(it.hp || 0),
        atk: Number(it.atk || 0),
        def: Number(it.def || 0),
        level: Number(it.level || 0),
        exp: Number(it.exp || 0),
        move_time_limit_ms: Number(it.moveTimeLimitMs || 0),
        has_key: Boolean(it.hasKey)
      })),
      map_objects: (msg.mapObjects || []).map((it) => ({
        x: Number(it.x || 0),
        y: Number(it.y || 0),
        floor: Number(it.floor || 1),
        type: String(it.type || ""),
        monster_name: String(it.monsterName || ""),
        monster_hp: Number(it.monsterHp || 0),
        monster_atk: Number(it.monsterAtk || 0),
        monster_def: Number(it.monsterDef || 0),
        monster_level: Number(it.monsterLevel || 0),
        monster_exp: Number(it.monsterExp || 0)
      })),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_SET_NAME_RSP) {
    const msg = SetNameRsp.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "SetNameRsp",
      ok: Boolean(msg.ok),
      reason: String(msg.reason || ""),
      name: String(msg.name || ""),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_RESET_PLAYER_RSP) {
    const msg = ResetPlayerRsp.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "ResetPlayerRsp",
      ok: Boolean(msg.ok),
      reason: String(msg.reason || ""),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_BATTLE_START_NTF) {
    const msg = BattleStartNtf.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "BattleStartNtf",
      floor: Number(msg.floor || 1),
      monster_x: Number(msg.monsterX || 0),
      monster_y: Number(msg.monsterY || 0),
      monster_name: String(msg.monsterName || ""),
      monster_hp: Number(msg.monsterHp || 0),
      monster_atk: Number(msg.monsterAtk || 0),
      monster_def: Number(msg.monsterDef || 0),
      monster_level: Number(msg.monsterLevel || 0),
      monster_exp: Number(msg.monsterExp || 0),
      player_hp: Number(msg.playerHp || 0),
      player_atk: Number(msg.playerAtk || 0),
      player_def: Number(msg.playerDef || 0),
      board_width: Number(msg.boardWidth || 0),
      board_height: Number(msg.boardHeight || 0),
      board_orbs: (msg.boardOrbs || []).map((n) => Number(n || 0)),
      move_time_limit_ms: Number(msg.moveTimeLimitMs || 0),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_BATTLE_RESOLVE_NTF) {
    const msg = BattleResolveNtf.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "BattleResolveNtf",
      ok: Boolean(msg.ok),
      reason: String(msg.reason || ""),
      cleared_orb_count: Number(msg.clearedOrbCount || 0),
      player_damage: Number(msg.playerDamage || 0),
      monster_damage: Number(msg.monsterDamage || 0),
      healed_hp: Number(msg.healedHp || 0),
      player_hp: Number(msg.playerHp || 0),
      monster_hp: Number(msg.monsterHp || 0),
      board_width: Number(msg.boardWidth || 0),
      board_height: Number(msg.boardHeight || 0),
      board_orbs: (msg.boardOrbs || []).map((n) => Number(n || 0)),
      combo_count: Number(msg.comboCount || 0),
      battle_end: Boolean(msg.battleEnd),
      victory: Boolean(msg.victory),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_BATTLE_END_NTF) {
    const msg = BattleEndNtf.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "BattleEndNtf",
      victory: Boolean(msg.victory),
      reward_exp: Number(msg.rewardExp || 0),
      player_hp: Number(msg.playerHp || 0),
      player_floor: Number(msg.playerFloor || 1),
      player_x: Number(msg.playerX || 0),
      player_y: Number(msg.playerY || 0),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  if (envelope.msgId === MSG_BATTLE_EVENT_NTF) {
    const msg = BattleEventNtf.decode(envelope.payload);
    return {
      msg_id: envelope.msgId,
      type: "BattleEventNtf",
      text: String(msg.text || ""),
      event_type: Number(msg.eventType || 0),
      attacker: String(msg.attacker || ""),
      target: String(msg.target || ""),
      damage: Number(msg.damage || 0),
      timestamp_ms: Number(envelope.timestampMs || 0)
    };
  }
  return {
    msg_id: Number(envelope.msgId || 0),
    type: "Unknown",
    payload_base64: Buffer.from(envelope.payload || []).toString("base64"),
    timestamp_ms: Number(envelope.timestampMs || 0)
  };
}

function parseWsMessage(json) {
  const msgId = Number(json.msg_id || 0);
  let payload = Buffer.alloc(0);
  if (msgId === MSG_FRAME_INPUT_REQ) {
    payload = FrameInputReq.encode(FrameInputReq.create({
      frameId: Number(json.frame_id || 0),
      inputBits: Number(json.input_bits || 0)
    })).finish();
  } else if (msgId === MSG_HEARTBEAT_REQ) {
    payload = HeartbeatReq.encode(HeartbeatReq.create({
      clientTimeMs: Number(json.client_time_ms || Date.now())
    })).finish();
  } else if (msgId === MSG_LOGIN_REQ) {
    payload = LoginReq.encode(LoginReq.create({
      account: String(json.account || ""),
      password: String(json.password || "")
    })).finish();
  } else if (msgId === MSG_SET_NAME_REQ) {
    payload = SetNameReq.encode(SetNameReq.create({
      name: String(json.name || "")
    })).finish();
  } else if (msgId === MSG_RESET_PLAYER_REQ) {
    payload = ResetPlayerReq.encode(ResetPlayerReq.create({})).finish();
  } else if (msgId === MSG_BATTLE_MOVE_REQ) {
    payload = BattleMoveReq.encode(BattleMoveReq.create({
      path: (json.path || []).map((p) => ({
        x: Number(p.x || 0),
        y: Number(p.y || 0)
      }))
    })).finish();
  } else {
    throw new Error(`unsupported msg_id=${msgId}, only 1, 3, 10, 13, 15 and 17 are accepted`);
  }

  const env = Envelope.encode(Envelope.create({
    msgId: msgId,
    payload,
    timestampMs: Date.now()
  })).finish();
  return encodePacket(Buffer.from(env));
}

function writeJson(res, statusCode, body) {
  res.writeHead(statusCode, {
    "Content-Type": "application/json; charset=utf-8",
    "Access-Control-Allow-Origin": "*",
    "Access-Control-Allow-Methods": "GET,POST,OPTIONS",
    "Access-Control-Allow-Headers": "Content-Type"
  });
  res.end(JSON.stringify(body));
}

const server = http.createServer((req, res) => {
  if (req.method === "OPTIONS") {
    writeJson(res, 200, { ok: true });
    return;
  }
  if (req.method === "GET" && req.url === "/healthz") {
    writeJson(res, 200, { ok: true, ws_port: WS_PORT, tcp_target: `${TCP_HOST}:${TCP_PORT}` });
    return;
  }
  const urlPath = (req.url || "/").split("?")[0];
  if (req.method === "GET" && (urlPath === "/" || urlPath === "/tester" || urlPath === "/frame_sync_tester.html")) {
    try {
      const html = fs.readFileSync(TESTER_HTML_PATH, "utf8");
      res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" });
      res.end(html);
    } catch (err) {
      writeJson(res, 500, { ok: false, reason: `tester html not found: ${err.message}` });
    }
    return;
  }
  if (req.method === "POST" && req.url === "/upload_map") {
    const chunks = [];
    let total = 0;
    req.on("data", (chunk) => {
      total += chunk.length;
      if (total > 2 * 1024 * 1024) {
        writeJson(res, 413, { ok: false, reason: "payload too large" });
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on("end", () => {
      try {
        const raw = Buffer.concat(chunks).toString("utf8");
        const parsed = JSON.parse(raw);
        if (!parsed || !Array.isArray(parsed.floors)) {
          writeJson(res, 400, { ok: false, reason: "invalid map format: floors[] required" });
          return;
        }
        fs.writeFileSync(MAP_CONFIG_PATH, `${JSON.stringify(parsed, null, 2)}\n`, "utf8");
        writeJson(res, 200, { ok: true, path: MAP_CONFIG_PATH });
      } catch (err) {
        writeJson(res, 400, { ok: false, reason: err.message || "invalid request body" });
      }
    });
    return;
  }
  writeJson(res, 404, { ok: false, reason: "not found" });
});

const wss = new WebSocket.Server({ server });
server.listen(WS_PORT, () => {
  console.log(`[gateway] ws/http listening on 0.0.0.0:${WS_PORT}, tcp target=${TCP_HOST}:${TCP_PORT}`);
  console.log(`[gateway] H5 tester: http://127.0.0.1:${WS_PORT}/  (ws json: ws://127.0.0.1:${WS_PORT})`);
});

wss.on("connection", (ws, req) => {
  const clientIp = resolveClientIp(req);
  const urlPath = (req.url || "/").split("?")[0];
  const binaryMode = urlPath === "/ws" || urlPath.endsWith("/ws");
  console.log(
    `[gateway] ws connected client_ip=${clientIp} path=${urlPath} mode=${binaryMode ? "protobuf" : "json"}`
  );

  const tcp = net.createConnection({ host: TCP_HOST, port: TCP_PORT });
  tcp.setKeepAlive(true, 15000);
  tcp.setNoDelay(true);
  const tcpInState = { buffer: Buffer.alloc(0) };
  const wsInState = { buffer: Buffer.alloc(0) };
  let tcpReady = false;
  let gatewayNudgeLeft = 5;

  function sendGatewayConnected() {
    if (binaryMode || ws.readyState !== WebSocket.OPEN) {
      return;
    }
    ws.send(JSON.stringify({
      type: "GatewayConnected",
      client_ip: clientIp,
      tcp_target: `${TCP_HOST}:${TCP_PORT}`
    }));
  }

  tcp.on("connect", () => {
    tcpReady = true;
    console.log(`[gateway] tcp connected for client_ip=${clientIp} target=${TCP_HOST}:${TCP_PORT}`);
    // Cocos/browser may attach ws.onmessage after tcp connect �� resend a few times.
    sendGatewayConnected();
    setTimeout(sendGatewayConnected, 120);
    setTimeout(sendGatewayConnected, 350);
    setTimeout(sendGatewayConnected, 700);
  });

  tcp.on("data", (chunk) => {
    try {
      const packets = decodePackets(tcpInState, chunk);
      for (const body of packets) {
        if (binaryMode) {
          ws.send(encodePacket(Buffer.from(body)), { binary: true });
        } else {
          const env = Envelope.decode(body);
          ws.send(JSON.stringify(toWsJson(env)));
        }
      }
    } catch (err) {
      const errMsg = JSON.stringify({ type: "GatewayError", message: err.message });
      if (binaryMode) {
        ws.close();
      } else {
        ws.send(errMsg);
      }
    }
  });

  tcp.on("error", (err) => {
    console.log(`[gateway] tcp error for client_ip=${clientIp}: ${err.message}`);
    if (!binaryMode) {
      try {
        ws.send(JSON.stringify({ type: "TcpError", message: err.message }));
      } catch (_) {
        // ignore
      }
      setTimeout(() => {
        try {
          ws.close();
        } catch (_) {
          // ignore
        }
      }, 150);
      return;
    }
    ws.close();
  });

  tcp.on("close", () => {
    console.log(`[gateway] tcp closed for client_ip=${clientIp}`);
    ws.close();
  });

  ws.on("message", (raw, isBinary) => {
    try {
      if (!binaryMode && tcpReady && gatewayNudgeLeft > 0) {
        gatewayNudgeLeft -= 1;
        sendGatewayConnected();
      }
      if (binaryMode || isBinary) {
        const buf = Buffer.isBuffer(raw) ? raw : Buffer.from(raw);
        const packets = decodePackets(wsInState, buf);
        for (const body of packets) {
          tcp.write(encodePacket(Buffer.from(body)));
        }
        return;
      }
      const json = JSON.parse(raw.toString());
      const packet = parseWsMessage(json);
      if (!tcpReady) {
        throw new Error("tcp to mmo_server not ready yet");
      }
      const canWrite = tcp.write(packet);
      if (!canWrite) {
        tcp.once("drain", () => {});
      }
      console.log(`[gateway] forwarded msg_id=${Number(json.msg_id || 0)} for client_ip=${clientIp}`);
    } catch (err) {
      if (!binaryMode) {
        ws.send(JSON.stringify({ type: "GatewayError", message: err.message }));
      } else {
        ws.close();
      }
    }
  });

  ws.on("close", () => {
    tcp.destroy();
    console.log(`[gateway] ws closed from client_ip=${clientIp}`);
  });

  ws.on("error", () => {
    tcp.destroy();
  });
});
