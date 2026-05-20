#include "net/network_server.h"

#include "auth/mongo_auth_store.h"
#include "common/logger.h"
#include "game/battle/battle_service.h"
#include "game/common/game_utils.h"
#include "game/config/game_config_loader.h"
#include "game/frame/frame_sync_service.h"
#include "game/movement/movement_service.h"
#include "messages.pb.h"
#include "net/packet_codec.h"

#include <ctime>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <random>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <set>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

namespace {
const uint32_t kMsgHeartbeatReq = 1;
const uint32_t kMsgHeartbeatRsp = 2;
const uint32_t kMsgFrameInputReq = 3;
const uint32_t kMsgFrameUpdateNtf = 4;
const uint32_t kMsgLoginReq = 10;
const uint32_t kMsgLoginRsp = 11;
const uint32_t kMsgLobbyStateNtf = 12;
const uint32_t kMsgSetNameReq = 13;
const uint32_t kMsgSetNameRsp = 14;
const uint32_t kMsgResetPlayerReq = 15;
const uint32_t kMsgResetPlayerRsp = 16;
const uint32_t kMsgBattleMoveReq = 17;
const uint32_t kMsgBattleStartNtf = 18;
const uint32_t kMsgBattleResolveNtf = 19;
const uint32_t kMsgBattleEndNtf = 20;
const uint32_t kMsgBattleEventNtf = 21;
const uint32_t kMsgSetBattlePartyReq = 22;
const uint32_t kMsgSetBattlePartyRsp = 23;
const uint32_t kGridSize = 10;
const uint32_t kDefaultHp = 100;
const uint32_t kDefaultAtk = 20;
const uint32_t kDefaultDef = 10;
const uint32_t kDefaultLevel = 1;
const uint64_t kDefaultExp = 0;
const int kFrameIntervalMs = 100;
const uint32_t kBattleBoardWidth = 6;
const uint32_t kBattleBoardHeight = 5;
// Board orb ids: 1-6 elements, 7 recovery, 8 shield. HP is player stat only (not on board).
const uint32_t kBattleHealOrbColor = 7;
const uint32_t kBattleShieldOrbColor = 8;
const uint32_t kBattleHealPerOrb = 10;
const uint32_t kBattleShieldPerOrb = 12;
const uint32_t kBattleMoveTimeLimitMs = 6000;
const char* kConfigDir = "configs";
const char* kPlayerBornConfigFile = "configs/player_born..xml";
const char* kMapConfigFile = "configs/map_10x10.json";
const int kDefaultStartFloor = 1;

std::string GetPeerEndpoint(socket_t fd) {
    sockaddr_storage addr;
    std::memset(&addr, 0, sizeof(addr));
    socklen_t len = static_cast<socklen_t>(sizeof(addr));
    if (getpeername(fd, reinterpret_cast<sockaddr*>(&addr), &len) != 0) {
        return "unknown";
    }

    char ip_buf[INET6_ADDRSTRLEN] = {0};
    uint16_t port = 0;
    if (addr.ss_family == AF_INET) {
        const sockaddr_in* addr4 = reinterpret_cast<const sockaddr_in*>(&addr);
        if (inet_ntop(AF_INET, &addr4->sin_addr, ip_buf, sizeof(ip_buf)) == NULL) {
            return "unknown";
        }
        port = ntohs(addr4->sin_port);
    } else if (addr.ss_family == AF_INET6) {
        const sockaddr_in6* addr6 = reinterpret_cast<const sockaddr_in6*>(&addr);
        if (inet_ntop(AF_INET6, &addr6->sin6_addr, ip_buf, sizeof(ip_buf)) == NULL) {
            return "unknown";
        }
        port = ntohs(addr6->sin6_port);
    } else {
        return "unknown";
    }

    std::ostringstream os;
    os << ip_buf << ":" << port;
    return os.str();
}

std::string StripPort(const std::string& endpoint) {
    const std::string::size_type pos = endpoint.rfind(':');
    if (pos == std::string::npos) {
        return endpoint;
    }
    return endpoint.substr(0, pos);
}

std::string BuildDefaultMapJson() {
    return "{\n"
           "  \"floors\": [\n"
           "    {\n"
           "      \"floor\": 1,\n"
           "      \"width\": 10,\n"
           "      \"height\": 10,\n"
           "      \"tiles\": [\n"
           "        {\"x\": 9, \"y\": 9, \"type\": \"stair_up\"}\n"
           "      ]\n"
           "    }\n"
           "  ]\n"
           "}\n";
}

}

NetworkServer::NetworkServer(const std::shared_ptr<MongoAuthStore>& auth_store)
    : proactor_(CreatePlatformProactor()),
      auth_store_(auth_store),
      running_(false),
      next_frame_id_(1),
      init_hp_(kDefaultHp),
      init_atk_(kDefaultAtk),
      init_def_(kDefaultDef),
      init_level_(kDefaultLevel),
      init_exp_(kDefaultExp),
      init_move_time_limit_ms_(kBattleMoveTimeLimitMs) {
    map_template_[kDefaultStartFloor] = std::vector<std::vector<MapTile> >(
        kGridSize, std::vector<MapTile>(kGridSize));
    for (uint32_t y = 0; y < kGridSize; ++y) {
        for (uint32_t x = 0; x < kGridSize; ++x) {
            MapTile& tile = map_template_[kDefaultStartFloor][y][x];
            tile.type = kTileEmpty;
            tile.monster_name = "Monster";
            tile.monster_hp = 100;
            tile.monster_atk = 20;
            tile.monster_def = 10;
            tile.monster_level = 1;
            tile.monster_exp = 30;
        }
    }
    PlayerBornConfig loaded_cfg;
    PlayerBornConfig defaults_cfg;
    defaults_cfg.hp = kDefaultHp;
    defaults_cfg.atk = kDefaultAtk;
    defaults_cfg.def = kDefaultDef;
    defaults_cfg.level = kDefaultLevel;
    defaults_cfg.exp = kDefaultExp;
    defaults_cfg.move_time_limit_ms = kBattleMoveTimeLimitMs;
    std::string cfg_err;
    if (EnsureAndLoadPlayerBornConfig(kConfigDir, kPlayerBornConfigFile, defaults_cfg, &loaded_cfg, &cfg_err)) {
        init_hp_ = loaded_cfg.hp;
        init_atk_ = loaded_cfg.atk;
        init_def_ = loaded_cfg.def;
        init_level_ = loaded_cfg.level;
        init_exp_ = loaded_cfg.exp;
        init_move_time_limit_ms_ = loaded_cfg.move_time_limit_ms;
    } else {
        Logger::Instance().Error("failed to load player_born config, use defaults: " + cfg_err);
    }
    if (!LoadMapConfig()) {
        Logger::Instance().Error(std::string("failed to load map config, using empty map: ") + kMapConfigFile);
    }
}

NetworkServer::~NetworkServer() {
    Stop();
}

bool NetworkServer::Start(const std::string& bind_ip, uint16_t bind_port) {
    if (!proactor_->Start(
        bind_ip,
        bind_port,
        std::bind(&NetworkServer::OnAccept, this, std::placeholders::_1),
        std::bind(&NetworkServer::OnRead, this, std::placeholders::_1, std::placeholders::_2),
        std::bind(&NetworkServer::OnClose, this, std::placeholders::_1))) {
        return false;
    }

    running_ = true;
    frame_thread_ = std::thread(&NetworkServer::FrameLoop, this);
    return true;
}

void NetworkServer::Stop() {
    running_ = false;
    if (frame_thread_.joinable()) {
        frame_thread_.join();
    }
    if (proactor_) {
        proactor_->Stop();
    }
}

void NetworkServer::OnAccept(socket_t fd) {
    std::lock_guard<std::mutex> lock(mutex_);
    session_buffers_[fd] = std::vector<uint8_t>();
    const std::string endpoint = GetPeerEndpoint(fd);
    session_endpoints_[fd] = endpoint;
    SessionAuth auth;
    auth.logged_in = false;
    auth.user_id = 0;
    auth.ip = StripPort(endpoint);
    auth.name = "";
    auth.hp = init_hp_;
    auth.atk = init_atk_;
    auth.def = init_def_;
    auth.level = init_level_;
    auth.exp = init_exp_;
    auth.move_time_limit_ms = init_move_time_limit_ms_;
    auth.grid_x = 0;
    auth.grid_y = 0;
    auth.floor = kDefaultStartFloor;
    auth.has_grid_pos = false;
    auth.has_key = false;
    session_auth_[fd] = auth;
    std::ostringstream os;
    os << "client connected fd=" << fd << " ip=" << endpoint;
    Logger::Instance().Info(os.str());
}

void NetworkServer::OnRead(socket_t fd, const std::vector<uint8_t>& bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    session_buffers_[fd].insert(session_buffers_[fd].end(), bytes.begin(), bytes.end());

    while (true) {
        mmo::net::Envelope env;
        if (!PacketCodec::TryDecode(&session_buffers_[fd], &env)) {
            break;
        }
        HandleEnvelope(fd, env);
    }
}

void NetworkServer::OnClose(socket_t fd) {
    std::lock_guard<std::mutex> lock(mutex_);
    bool need_broadcast_lobby = false;
    session_buffers_.erase(fd);
    std::string endpoint = "unknown";
    std::map<socket_t, std::string>::iterator endpoint_it = session_endpoints_.find(fd);
    if (endpoint_it != session_endpoints_.end()) {
        endpoint = endpoint_it->second;
        session_endpoints_.erase(endpoint_it);
    }
    std::map<socket_t, SessionAuth>::iterator auth_it = session_auth_.find(fd);
    if (auth_it != session_auth_.end()) {
        need_broadcast_lobby = auth_it->second.logged_in;
        if (auth_it->second.logged_in) {
            PersistSessionPositionLocked(fd);
        }
        session_auth_.erase(auth_it);
    }
    session_maps_.erase(fd);
    battle_sessions_.erase(fd);
    std::ostringstream os;
    os << "client disconnected fd=" << fd << " ip=" << endpoint;
    Logger::Instance().Info(os.str());
    if (need_broadcast_lobby) {
        BroadcastLobbyStateLocked();
    }
}

void NetworkServer::HandleEnvelope(socket_t fd, const mmo::net::Envelope& envelope) {
    if (envelope.msg_id() == kMsgLoginReq) {
        HandleLogin(fd, envelope);
        return;
    }

    if (envelope.msg_id() == kMsgHeartbeatReq) {
        mmo::net::HeartbeatReq req;
        if (!req.ParseFromString(envelope.payload())) {
            Logger::Instance().Error("invalid heartbeat req payload");
            return;
        }

        mmo::net::HeartbeatRsp rsp;
        rsp.set_server_time_ms(static_cast<uint64_t>(std::time(NULL)) * 1000ULL);

        mmo::net::Envelope out;
        out.set_msg_id(kMsgHeartbeatRsp);
        out.set_timestamp_ms(static_cast<uint64_t>(std::time(NULL)) * 1000ULL);
        std::string payload;
        rsp.SerializeToString(&payload);
        out.set_payload(payload);

        std::vector<uint8_t> bytes;
        if (PacketCodec::Encode(out, &bytes)) {
            proactor_->AsyncWrite(fd, bytes);
        }
        return;
    }
    if (envelope.msg_id() == kMsgFrameInputReq) {
        std::map<socket_t, SessionAuth>::const_iterator auth_it = session_auth_.find(fd);
        if (auth_it == session_auth_.end() || !auth_it->second.logged_in) {
            Logger::Instance().Error("frame input rejected: client not logged in");
            return;
        }
        std::map<socket_t, BattleSession>::const_iterator battle_it = battle_sessions_.find(fd);
        if (battle_it != battle_sessions_.end() && battle_it->second.active) {
            Logger::Instance().Info("frame input rejected: player in battle");
            return;
        }
        mmo::net::FrameInputReq req;
        if (!req.ParseFromString(envelope.payload())) {
            Logger::Instance().Error("invalid frame input payload");
            return;
        }
        if (!req.has_frame_id()) {
            Logger::Instance().Error("frame input missing frame_id");
            return;
        }

        PendingInput input;
        input.fd = fd;
        input.user_id = auth_it->second.user_id;
        input.input_bits = req.input_bits();
        pending_frame_inputs_[req.frame_id()].push_back(input);
        std::ostringstream os;
        os << "frame input accepted fd=" << fd
           << " user_id=" << auth_it->second.user_id
           << " frame_id=" << req.frame_id()
           << " input_bits=" << req.input_bits();
        Logger::Instance().Info(os.str());
        return;
    }

    if (envelope.msg_id() == kMsgSetNameReq) {
        HandleSetName(fd, envelope);
        return;
    }
    if (envelope.msg_id() == kMsgResetPlayerReq) {
        HandleResetPlayer(fd, envelope);
        return;
    }
    if (envelope.msg_id() == kMsgSetBattlePartyReq) {
        HandleSetBattleParty(fd, envelope);
        return;
    }
    if (envelope.msg_id() == kMsgBattleMoveReq) {
        HandleBattleMove(fd, envelope);
        return;
    }

    std::ostringstream os;
    os << "recv msg_id=" << envelope.msg_id() << " fd=" << fd;
    Logger::Instance().Info(os.str());
}

void NetworkServer::HandleSetName(socket_t fd, const mmo::net::Envelope& envelope) {
    std::map<socket_t, SessionAuth>::iterator auth_it = session_auth_.find(fd);
    if (auth_it == session_auth_.end() || !auth_it->second.logged_in) {
        mmo::net::SetNameRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("client not logged in");
        rsp.set_name("");
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgSetNameRsp, payload);
        return;
    }

    mmo::net::SetNameReq req;
    if (!req.ParseFromString(envelope.payload())) {
        mmo::net::SetNameRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("invalid set name payload");
        rsp.set_name(auth_it->second.name);
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgSetNameRsp, payload);
        return;
    }

    std::string new_name = req.name();
    if (new_name.empty()) {
        mmo::net::SetNameRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("name is empty");
        rsp.set_name(auth_it->second.name);
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgSetNameRsp, payload);
        return;
    }
    if (new_name.size() > 24) {
        new_name = new_name.substr(0, 24);
    }
    if (new_name.find('|') != std::string::npos) {
        mmo::net::SetNameRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("name contains invalid character");
        rsp.set_name(auth_it->second.name);
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgSetNameRsp, payload);
        return;
    }
    if (auth_store_) {
        std::string save_err;
        if (!auth_store_->UpdatePlayerName(auth_it->second.user_id, new_name, &save_err)) {
            mmo::net::SetNameRsp rsp;
            rsp.set_ok(false);
            rsp.set_reason(save_err.empty() ? "save name failed" : save_err);
            rsp.set_name(auth_it->second.name);
            std::string payload;
            rsp.SerializeToString(&payload);
            SendEnvelope(fd, kMsgSetNameRsp, payload);
            return;
        }
    }
    auth_it->second.name = new_name;
    {
        std::ostringstream os;
        os << "set name success fd=" << fd
           << " user_id=" << auth_it->second.user_id
           << " name=" << auth_it->second.name;
        Logger::Instance().Info(os.str());
    }

    mmo::net::SetNameRsp rsp;
    rsp.set_ok(true);
    rsp.set_reason("");
    rsp.set_name(auth_it->second.name);
    std::string payload;
    rsp.SerializeToString(&payload);
    SendEnvelope(fd, kMsgSetNameRsp, payload);

    BroadcastLobbyStateLocked();
}

void NetworkServer::HandleResetPlayer(socket_t fd, const mmo::net::Envelope& envelope) {
    (void)envelope;
    std::map<socket_t, SessionAuth>::iterator auth_it = session_auth_.find(fd);
    if (auth_it == session_auth_.end() || !auth_it->second.logged_in) {
        mmo::net::ResetPlayerRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("client not logged in");
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgResetPlayerRsp, payload);
        return;
    }

    auth_it->second.hp = init_hp_;
    auth_it->second.atk = init_atk_;
    auth_it->second.def = init_def_;
    auth_it->second.level = 1;
    auth_it->second.exp = init_exp_;
    auth_it->second.move_time_limit_ms = init_move_time_limit_ms_;
    auth_it->second.has_key = false;
    auth_it->second.floor = kDefaultStartFloor;
    battle_sessions_.erase(fd);
    ResetSessionMapLocked(fd);

    if (!AssignSpawnPositionLocked(fd)) {
        mmo::net::ResetPlayerRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("map is full");
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgResetPlayerRsp, payload);
        return;
    }

    if (auth_store_) {
        MongoAuthStore::PlayerProfile profile;
        SessionAuthToProfileLocked(auth_it->second, &profile);
        std::string err;
        if (!auth_store_->UpdatePlayerProfile(auth_it->second.user_id, profile, &err)) {
            mmo::net::ResetPlayerRsp rsp;
            rsp.set_ok(false);
            rsp.set_reason(err.empty() ? "save profile failed" : err);
            std::string payload;
            rsp.SerializeToString(&payload);
            SendEnvelope(fd, kMsgResetPlayerRsp, payload);
            return;
        }
    }

    mmo::net::ResetPlayerRsp rsp;
    rsp.set_ok(true);
    rsp.set_reason("");
    std::string payload;
    rsp.SerializeToString(&payload);
    SendEnvelope(fd, kMsgResetPlayerRsp, payload);

    BroadcastLobbyStateLocked();
}

void NetworkServer::HandleSetBattleParty(socket_t fd, const mmo::net::Envelope& envelope) {
    std::map<socket_t, SessionAuth>::iterator auth_it = session_auth_.find(fd);
    if (auth_it == session_auth_.end()) {
        return;
    }
    mmo::net::SetBattlePartyReq req;
    mmo::net::SetBattlePartyRsp rsp;
    if (!req.ParseFromString(envelope.payload())) {
        rsp.set_ok(false);
        rsp.set_reason("invalid party payload");
    } else {
        auth_it->second.adventure_party.clear();
        const int n = req.cats_size();
        if (n < 1 || n > 5) {
            rsp.set_ok(false);
            rsp.set_reason("party must have 1 to 5 cats");
        } else {
            std::set<std::string> seen_ids;
            bool party_ok = true;
            for (int i = 0; i < n; ++i) {
                const std::string cid = req.cats(i).cat_id();
                if (cid.empty() || !seen_ids.insert(cid).second) {
                    party_ok = false;
                    break;
                }
                auth_it->second.adventure_party.push_back(battle_service::CatFromSnap(req.cats(i)));
            }
            if (!party_ok || auth_it->second.adventure_party.size() != static_cast<size_t>(n)) {
                auth_it->second.adventure_party.clear();
                rsp.set_ok(false);
                rsp.set_reason("duplicate or empty cat in party");
            } else {
                rsp.set_ok(true);
                rsp.set_reason("");
            }
        }
    }
    std::string payload;
    rsp.SerializeToString(&payload);
    SendEnvelope(fd, kMsgSetBattlePartyRsp, payload);
}

void NetworkServer::HandleBattleMove(socket_t fd, const mmo::net::Envelope& envelope) {
    std::map<socket_t, SessionAuth>::iterator auth_it = session_auth_.find(fd);
    std::map<socket_t, BattleSession>::iterator battle_it = battle_sessions_.find(fd);
    if (auth_it == session_auth_.end()) {
        return;
    }
    if (battle_it == battle_sessions_.end() || !battle_it->second.active) {
        BattleSession stub;
        stub.board_width = kBattleBoardWidth;
        stub.board_height = kBattleBoardHeight;
        stub.board_orbs.assign(static_cast<size_t>(kBattleBoardWidth * kBattleBoardHeight), 0u);
        SendBattleResolveLocked(fd, stub, auth_it->second, false, "no active battle", 0, 0, 0, 0, 0, 0, 0, 0, false, false,
                                std::vector<battle_service::BattleCatUnit>(), 0, 0, 0);
        return;
    }
    mmo::net::BattleMoveReq req;
    if (!req.ParseFromString(envelope.payload())) {
        SendBattleResolveLocked(fd, battle_it->second, auth_it->second, false, "invalid battle move payload",
                                0, 0, 0, 0, 0, 0, 0, 0, false, false, battle_it->second.party, 0, 0, 0);
        return;
    }
    if (req.has_active_cat_index()) {
        battle_it->second.active_cat_index = req.active_cat_index();
    }
    std::vector<mmo::net::BattleOrbPos> path;
    for (int i = 0; i < req.path_size(); ++i) {
        path.push_back(req.path(i));
    }
    ResolveBattleTurnLocked(fd, &auth_it->second, &battle_it->second, path);
}

bool NetworkServer::StartBattleLocked(socket_t fd, SessionAuth* auth, uint32_t monster_x, uint32_t monster_y) {
    if (!auth) {
        return false;
    }
    std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsMutableLocked(fd);
    if (!floors) {
        return false;
    }
    std::map<int, std::vector<std::vector<MapTile> > >::iterator floor_it = floors->find(auth->floor);
    if (floor_it == floors->end()) {
        return false;
    }
    MapTile& tile = floor_it->second[monster_y][monster_x];
    if (tile.type != kTileMonster) {
        return false;
    }

    BattleSession battle;
    battle.active = true;
    battle.battle_key = MonsterBattleKey(auth->floor, monster_x, monster_y);
    battle.floor = auth->floor;
    battle.monster_x = monster_x;
    battle.monster_y = monster_y;
    battle.monster_name = tile.monster_name;
    battle.monster_hp = tile.monster_hp;
    battle.monster_atk = tile.monster_atk;
    battle.monster_def = tile.monster_def;
    battle.monster_level = tile.monster_level;
    battle.monster_exp = tile.monster_exp;
    battle.board_width = kBattleBoardWidth;
    battle.board_height = kBattleBoardHeight;
    battle.deadline_ms = 0;
    battle.board_orbs.resize(kBattleBoardWidth * kBattleBoardHeight);
    for (size_t i = 0; i < battle.board_orbs.size(); ++i) {
        battle.board_orbs[i] = RandomBoardOrb();
    }
    battle.party = auth->adventure_party;
    if (battle.party.empty() || battle.party.size() > 5) {
        return false;
    }
    battle.active_cat_index = 0;
    for (size_t i = 0; i < battle.party.size(); ++i) {
        battle.party[i].turn_shield = 0;
    }
    battle_sessions_[fd] = battle;

    const uint32_t turn_ms = battle_service::SumAliveAgilityMs(battle.party);

    mmo::net::BattleStartNtf ntf;
    ntf.set_floor(battle.floor);
    ntf.set_monster_x(battle.monster_x);
    ntf.set_monster_y(battle.monster_y);
    ntf.set_monster_name(battle.monster_name);
    ntf.set_monster_hp(battle.monster_hp);
    ntf.set_monster_atk(battle.monster_atk);
    ntf.set_monster_def(battle.monster_def);
    ntf.set_monster_level(battle.monster_level);
    ntf.set_monster_exp(battle.monster_exp);
    ntf.set_player_hp(auth->hp);
    ntf.set_player_atk(auth->atk);
    ntf.set_player_def(auth->def);
    ntf.set_board_width(battle.board_width);
    ntf.set_board_height(battle.board_height);
    ntf.set_move_time_limit_ms(turn_ms);
    ntf.set_active_cat_index(battle.active_cat_index);
    for (size_t i = 0; i < battle.party.size(); ++i) {
        mmo::net::BattleCatSnap* snap = ntf.add_party_cats();
        battle_service::FillCatSnap(battle.party[i], snap);
    }
    for (size_t i = 0; i < battle.board_orbs.size(); ++i) {
        ntf.add_board_orbs(battle.board_orbs[i]);
    }
    std::string payload;
    ntf.SerializeToString(&payload);
    SendEnvelope(fd, kMsgBattleStartNtf, payload);
    return true;
}

bool NetworkServer::ResolveBattleTurnLocked(socket_t fd,
                                            SessionAuth* auth,
                                            BattleSession* battle,
                                            const std::vector<mmo::net::BattleOrbPos>& path) {
    if (!auth || !battle || !battle->active) {
        return false;
    }
    std::string path_reason;
    if (battle->party.empty()) {
        SendBattleResolveLocked(fd, *battle, *auth, false, "party not set", 0, 0, 0, 0, 0, 0, 0, 0, false, false,
                                battle->party, battle->active_cat_index, 0, 0);
        return false;
    }
    if (battle_service::AllPartyDead(battle->party)) {
        SendBattleResolveLocked(fd, *battle, *auth, false, "all cats defeated", 0, 0, 0, 0, 0, 0, 0, 0, true, false,
                                battle->party, battle->active_cat_index, 0, 0);
        battle_sessions_.erase(fd);
        return false;
    }
    if (battle->active_cat_index >= battle->party.size()) {
        battle->active_cat_index = 0;
    }
    if (!battle->party[battle->active_cat_index].Alive()) {
        SendBattleResolveLocked(fd, *battle, *auth, false, "active cat cannot fight", 0, 0, 0, 0, 0, 0, 0, 0, false,
                                false, battle->party, battle->active_cat_index, 0, 0);
        return false;
    }
    if (!battle_service::ValidateAndApplyPath(
            &battle->board_orbs, battle->board_width, battle->board_height, path, &path_reason)) {
        SendBattleResolveLocked(fd, *battle, *auth, false, path_reason, 0, 0, 0, 0, 0, 0, 0, 0, false, false,
                                battle->party, battle->active_cat_index, 0, 0);
        return false;
    }
    const battle_service::TurnCalcResult calc = battle_service::ResolveBoardPartyTurn(
        &battle->board_orbs,
        battle->board_width,
        battle->board_height,
        &battle->party,
        battle->active_cat_index,
        kBattleHealOrbColor,
        kBattleHealPerOrb,
        kBattleShieldOrbColor,
        kBattleShieldPerOrb,
        battle->monster_hp);
    const uint32_t cleared_total = calc.cleared_total;
    const uint32_t combo_count = calc.combo_count;
    const uint64_t player_damage = calc.player_damage;
    const uint32_t healed_hp = calc.healed_hp;
    const uint32_t turn_shield = calc.shield_gained;
    battle->monster_hp = calc.monster_hp_after_damage;

    uint32_t monster_damage = 0;
    uint32_t shield_blocked = 0;
    uint32_t monster_hp_damage = 0;
    uint32_t monster_target_cat = 0;
    bool battle_end = false;
    bool victory = false;
    uint64_t reward_exp = 0;
    if (battle->monster_hp == 0) {
        battle_end = true;
        victory = true;
        reward_exp = battle->monster_exp;
        auth->exp += reward_exp;
        std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsMutableLocked(fd);
        if (floors) {
            std::map<int, std::vector<std::vector<MapTile> > >::iterator floor_it = floors->find(battle->floor);
            if (floor_it != floors->end()) {
                floor_it->second[battle->monster_y][battle->monster_x].type = kTileEmpty;
            }
        }
    } else if (!battle_service::AllPartyDead(battle->party)) {
        monster_target_cat = static_cast<uint32_t>(battle_service::PickRandomAliveCatIndex(battle->party));
        battle_service::BattleCatUnit& target = battle->party[monster_target_cat];
        const int md = static_cast<int>(battle->monster_atk) - static_cast<int>(target.def);
        monster_damage = static_cast<uint32_t>(md <= 0 ? 1 : md);
        battle_service::ApplyMonsterHitToCat(&target, monster_damage, &shield_blocked, &monster_hp_damage);
        const std::string target_name = target.id.empty() ? "cat" : target.id;
        BroadcastBattleEventLocked(1, battle->monster_name, target_name, monster_hp_damage, "");
        if (battle_service::AllPartyDead(battle->party)) {
            auth->has_key = false;
            auth->floor = kDefaultStartFloor;
            AssignSpawnPositionOnFloorLocked(fd, kDefaultStartFloor);
            auth->hp = init_hp_;
            battle_end = true;
            victory = false;
        }
    } else {
        battle_end = true;
        victory = false;
    }
    SendBattleResolveLocked(fd, *battle, *auth, true, "", cleared_total, player_damage, monster_damage, healed_hp,
                            turn_shield, shield_blocked, monster_hp_damage, combo_count, battle_end, victory,
                            battle->party, battle->active_cat_index, monster_target_cat, &calc.cat_damage);
    {
        const std::string attacker = auth->name.empty() ? ("player_" + std::to_string(static_cast<unsigned long long>(auth->user_id))) : auth->name;
        BroadcastBattleEventLocked(1, attacker, battle->monster_name, player_damage, "");
    }
    if (battle_end) {
        const std::string attacker = auth->name.empty() ? ("player_" + std::to_string(static_cast<unsigned long long>(auth->user_id))) : auth->name;
        if (victory) {
            BroadcastBattleEventLocked(2, attacker, battle->monster_name, 0, "");
        } else {
            BroadcastBattleEventLocked(3, attacker, battle->monster_name, 0, "");
        }
        SendBattleEndLocked(fd, *auth, victory, reward_exp);
        battle_sessions_.erase(fd);
        BroadcastLobbyStateLocked();
    } else {
        battle->deadline_ms = 0;
    }
    return true;
}

void NetworkServer::SendBattleResolveLocked(socket_t fd,
                                            const BattleSession& battle,
                                            const SessionAuth& auth,
                                            bool ok,
                                            const std::string& reason,
                                            uint32_t cleared_count,
                                            uint64_t player_damage,
                                            uint32_t monster_damage,
                                            uint32_t healed_hp,
                                            uint32_t player_shield,
                                            uint32_t shield_blocked,
                                            uint32_t monster_hp_damage,
                                            uint32_t combo_count,
                                            bool battle_end,
                                            bool victory,
                                            const std::vector<battle_service::BattleCatUnit>& party,
                                            uint32_t active_cat_index,
                                            uint32_t monster_target_cat,
                                            const std::vector<uint64_t>* cat_damage) {
    mmo::net::BattleResolveNtf ntf;
    ntf.set_ok(ok);
    ntf.set_reason(reason);
    ntf.set_cleared_orb_count(cleared_count);
    ntf.set_player_damage(player_damage);
    ntf.set_monster_damage(monster_damage);
    ntf.set_player_hp(auth.hp);
    ntf.set_monster_hp(battle.monster_hp);
    ntf.set_healed_hp(healed_hp);
    ntf.set_player_shield(player_shield);
    ntf.set_shield_blocked(shield_blocked);
    ntf.set_monster_hp_damage(monster_hp_damage);
    ntf.set_board_width(battle.board_width);
    ntf.set_board_height(battle.board_height);
    ntf.set_combo_count(combo_count);
    ntf.set_battle_end(battle_end);
    ntf.set_victory(victory);
    ntf.set_active_cat_index(active_cat_index);
    ntf.set_monster_target_cat(monster_target_cat);
    for (size_t i = 0; i < party.size(); ++i) {
        mmo::net::BattleCatSnap* snap = ntf.add_party_cats();
        battle_service::FillCatSnap(party[i], snap);
        if (cat_damage && i < cat_damage->size()) {
            const uint64_t dmg = std::min((*cat_damage)[i], static_cast<uint64_t>(999999));
            snap->set_damage_dealt(dmg);
        }
        if (i == active_cat_index && player_shield > 0) {
            snap->set_shield_gained(player_shield);
        }
    }
    for (size_t i = 0; i < battle.board_orbs.size(); ++i) {
        ntf.add_board_orbs(battle.board_orbs[i]);
    }
    std::string payload;
    ntf.SerializeToString(&payload);
    SendEnvelope(fd, kMsgBattleResolveNtf, payload);
}

void NetworkServer::SendBattleEndLocked(socket_t fd, const SessionAuth& auth, bool victory, uint64_t reward_exp) {
    mmo::net::BattleEndNtf ntf;
    ntf.set_victory(victory);
    ntf.set_reward_exp(reward_exp);
    ntf.set_player_hp(auth.hp);
    ntf.set_player_floor(auth.floor);
    ntf.set_player_x(auth.grid_x);
    ntf.set_player_y(auth.grid_y);
    std::string payload;
    ntf.SerializeToString(&payload);
    SendEnvelope(fd, kMsgBattleEndNtf, payload);
}

void NetworkServer::BroadcastBattleEventLocked(uint32_t event_type,
                                               const std::string& attacker,
                                               const std::string& target,
                                               uint64_t damage,
                                               const std::string& text) {
    mmo::net::BattleEventNtf ntf;
    ntf.set_event_type(event_type);
    ntf.set_attacker(attacker);
    ntf.set_target(target);
    ntf.set_damage(damage);
    ntf.set_text(text);
    std::string payload;
    ntf.SerializeToString(&payload);
    for (std::map<socket_t, SessionAuth>::const_iterator it = session_auth_.begin();
         it != session_auth_.end();
         ++it) {
        if (!it->second.logged_in) {
            continue;
        }
        SendEnvelope(it->first, kMsgBattleEventNtf, payload);
    }
}

void NetworkServer::HandleLogin(socket_t fd, const mmo::net::Envelope& envelope) {
    mmo::net::LoginReq req;
    if (!req.ParseFromString(envelope.payload())) {
        Logger::Instance().Error("invalid login req payload");
        mmo::net::LoginRsp rsp;
        rsp.set_ok(false);
        rsp.set_reason("invalid login request");
        rsp.set_user_id(0);
        rsp.set_is_new_user(false);
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgLoginRsp, payload);
        return;
    }

    mmo::net::LoginRsp rsp;
    rsp.set_ok(false);
    rsp.set_is_new_user(false);
    rsp.set_user_id(0);

    const std::string account = req.account();
    const std::string password = req.password();
    bool is_new_user = false;
    uint64_t user_id = 0;
    std::string reason;
    if (!auth_store_ || !auth_store_->LoginOrRegister(account, password, &is_new_user, &user_id, &reason)) {
        rsp.set_reason(reason.empty() ? "login failed" : reason);
        std::string payload;
        rsp.SerializeToString(&payload);
        SendEnvelope(fd, kMsgLoginRsp, payload);
        std::ostringstream os;
        os << "login failed fd=" << fd << " account=" << account
           << " reason=" << rsp.reason();
        Logger::Instance().Error(os.str());
        return;
    }

    std::map<socket_t, SessionAuth>::iterator auth_it = session_auth_.find(fd);
    if (auth_it == session_auth_.end()) {
        Logger::Instance().Error("session not found during login");
        rsp.set_ok(false);
        rsp.set_reason("session not found");
        rsp.set_user_id(0);
        rsp.set_is_new_user(false);
        std::string fail_payload;
        rsp.SerializeToString(&fail_payload);
        SendEnvelope(fd, kMsgLoginRsp, fail_payload);
        return;
    }
    auth_it->second.logged_in = true;
    auth_it->second.user_id = user_id;
    auth_it->second.account = account;
    auth_it->second.has_key = false;
    auth_it->second.floor = kDefaultStartFloor;
    EnsureSessionMapLocked(fd);
    {
        MongoAuthStore::PlayerProfile defaults;
        {
            std::ostringstream name_os;
            name_os << "player_" << user_id;
            defaults.name = name_os.str();
        }
        defaults.hp = init_hp_;
        defaults.atk = init_atk_;
        defaults.def = init_def_;
        defaults.level = init_level_;
        defaults.exp = init_exp_;
        defaults.grid_x = 0;
        defaults.grid_y = 0;
        defaults.floor = kDefaultStartFloor;
        defaults.has_grid_pos = false;

        MongoAuthStore::PlayerProfile loaded = defaults;
        std::string profile_err;
        bool has_saved_pos = false;
        if (auth_store_ && auth_store_->LoadPlayerProfile(user_id, defaults, &loaded, &profile_err)) {
            auth_it->second.name = loaded.name;
            auth_it->second.hp = loaded.hp;
            auth_it->second.atk = loaded.atk;
            auth_it->second.def = loaded.def;
            auth_it->second.level = loaded.level;
            auth_it->second.exp = loaded.exp;
            auth_it->second.move_time_limit_ms = init_move_time_limit_ms_;
            if (loaded.has_grid_pos && loaded.grid_x < kGridSize && loaded.grid_y < kGridSize &&
                !IsMapBlockedForSpawnLocked(fd, loaded.grid_x, loaded.grid_y, loaded.floor)) {
                auth_it->second.grid_x = loaded.grid_x;
                auth_it->second.grid_y = loaded.grid_y;
                auth_it->second.floor = loaded.floor;
                auth_it->second.has_grid_pos = true;
                has_saved_pos = true;
            }
        } else {
            auth_it->second.name = defaults.name;
            auth_it->second.hp = defaults.hp;
            auth_it->second.atk = defaults.atk;
            auth_it->second.def = defaults.def;
            auth_it->second.level = defaults.level;
            auth_it->second.exp = defaults.exp;
            auth_it->second.move_time_limit_ms = init_move_time_limit_ms_;
            if (!profile_err.empty()) {
                Logger::Instance().Error("load player profile failed: " + profile_err);
            }
        }
        if (!has_saved_pos && !AssignSpawnPositionLocked(fd)) {
            Logger::Instance().Error("spawn assignment failed: map is full");
            auth_it->second.logged_in = false;
            auth_it->second.user_id = 0;
            auth_it->second.account = "";
            auth_it->second.name = "";
            auth_it->second.has_key = false;
            auth_it->second.floor = kDefaultStartFloor;
            rsp.set_ok(false);
            rsp.set_reason("map is full");
            std::string fail_payload;
            rsp.SerializeToString(&fail_payload);
            SendEnvelope(fd, kMsgLoginRsp, fail_payload);
            return;
        }
    }

    rsp.set_ok(true);
    rsp.set_reason("");
    rsp.set_user_id(user_id);
    rsp.set_is_new_user(is_new_user);
    std::string payload;
    rsp.SerializeToString(&payload);
    SendEnvelope(fd, kMsgLoginRsp, payload);

    std::ostringstream os;
    os << "login success fd=" << fd << " account=" << account
       << " user_id=" << user_id
       << " is_new_user=" << (is_new_user ? "true" : "false");
    Logger::Instance().Info(os.str());

    BroadcastLobbyStateLocked();
}

void NetworkServer::BroadcastLobbyStateLocked() {
    std::vector<socket_t> sessions;
    for (std::map<socket_t, SessionAuth>::const_iterator it = session_auth_.begin();
         it != session_auth_.end();
         ++it) {
        if (!it->second.logged_in) {
            continue;
        }
        sessions.push_back(it->first);
    }

    // Caller must already hold mutex_ (OnRead/OnClose/Handle*Locked paths).
    for (size_t i = 0; i < sessions.size(); ++i) {
        int self_floor = 1;
        std::vector<mmo::net::PlayerGridState> players;
        std::vector<mmo::net::MapObjectState> map_objects;
        std::map<socket_t, SessionAuth>::const_iterator self_it = session_auth_.find(sessions[i]);
        if (self_it == session_auth_.end() || !self_it->second.logged_in) {
            continue;
        }
        self_floor = self_it->second.floor;
        EnsureSessionMapLocked(sessions[i]);
        players = BuildSelfPlayerStateLocked(sessions[i]);
        map_objects = BuildMapObjectsLocked(sessions[i], self_floor);

        mmo::net::LobbyStateNtf ntf;
        ntf.set_online_count(static_cast<uint32_t>(players.size()));
        for (size_t j = 0; j < players.size(); ++j) {
            ntf.add_online_player_ids(players[j].user_id());
            mmo::net::PlayerGridState* out = ntf.add_players();
            out->set_user_id(players[j].user_id());
            out->set_x(players[j].x());
            out->set_y(players[j].y());
            out->set_floor(players[j].floor());
            out->set_name(players[j].name());
            out->set_hp(players[j].hp());
            out->set_atk(players[j].atk());
            out->set_def(players[j].def());
            out->set_level(players[j].level());
            out->set_exp(players[j].exp());
            out->set_has_key(players[j].has_key());
        }
        for (size_t j = 0; j < map_objects.size(); ++j) {
            mmo::net::MapObjectState* out = ntf.add_map_objects();
            out->set_x(map_objects[j].x());
            out->set_y(map_objects[j].y());
            out->set_floor(map_objects[j].floor());
            out->set_type(map_objects[j].type());
            out->set_monster_name(map_objects[j].monster_name());
            out->set_monster_hp(map_objects[j].monster_hp());
            out->set_monster_atk(map_objects[j].monster_atk());
            out->set_monster_def(map_objects[j].monster_def());
            out->set_monster_level(map_objects[j].monster_level());
            out->set_monster_exp(map_objects[j].monster_exp());
        }

        std::string payload;
        if (ntf.SerializeToString(&payload)) {
            SendEnvelope(sessions[i], kMsgLobbyStateNtf, payload);
        }
    }
}

void NetworkServer::SendEnvelope(socket_t fd, uint32_t msg_id, const std::string& payload) {
    mmo::net::Envelope out;
    out.set_msg_id(msg_id);
    out.set_timestamp_ms(static_cast<uint64_t>(std::time(NULL)) * 1000ULL);
    out.set_payload(payload);
    std::vector<uint8_t> bytes;
    if (!PacketCodec::Encode(out, &bytes)) {
        Logger::Instance().Error("encode envelope failed");
        return;
    }
    proactor_->AsyncWrite(fd, bytes);
}

void NetworkServer::FrameLoop() {
    while (running_) {
        std::vector<PendingInput> inputs;
        uint32_t frame_id = 0;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            frame_id = next_frame_id_;
            ++next_frame_id_;
            inputs = frame_sync_service::PopAndDropLateInputs<PendingInput>(
                &pending_frame_inputs_, frame_id,
                [&](uint32_t server_frame, uint32_t dropped_frame, const std::vector<PendingInput>& dropped_inputs) {
                    std::ostringstream os;
                    os << "dropping late inputs: server_frame=" << server_frame
                       << " dropped_frame=" << dropped_frame
                       << " count=" << dropped_inputs.size();
                    if (!dropped_inputs.empty()) {
                        os << " first_user_id=" << dropped_inputs[0].user_id
                           << " first_input_bits=" << dropped_inputs[0].input_bits;
                    }
                    Logger::Instance().Info(os.str());
                });

            // Authoritative movement: apply only at the frame boundary.
            frame_sync_service::SortInputsByUser(&inputs);
            for (size_t i = 0; i < inputs.size(); ++i) {
                const bool moved = ApplyMoveLocked(inputs[i].fd, inputs[i].input_bits);
                if (!moved) {
                    std::ostringstream os;
                    os << "frame move rejected frame_id=" << frame_id
                       << " user_id=" << inputs[i].user_id
                       << " input_bits=" << inputs[i].input_bits;
                    Logger::Instance().Info(os.str());
                }
            }
        }
        BroadcastFrame(frame_id, inputs);
        std::this_thread::sleep_for(std::chrono::milliseconds(kFrameIntervalMs));
    }
}

void NetworkServer::BroadcastFrame(uint32_t frame_id, const std::vector<PendingInput>& inputs) {
    std::vector<socket_t> sessions;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (std::map<socket_t, std::vector<uint8_t> >::const_iterator it = session_buffers_.begin();
             it != session_buffers_.end();
             ++it) {
            sessions.push_back(it->first);
        }
    }
    if (sessions.empty()) {
        return;
    }

    {
        // Avoid spamming logs every frame with input_count=0.
        // Log when there's at least one input, otherwise only every N frames.
        const bool should_log = !inputs.empty() || (frame_id % 2000 == 0);
        if (should_log) {
            std::ostringstream os;
            os << "broadcast frame frame_id=" << frame_id
               << " input_count=" << inputs.size()
               << " session_count=" << sessions.size();
            Logger::Instance().Info(os.str());
        }
    }

    for (size_t i = 0; i < sessions.size(); ++i) {
        int self_floor = 1;
        std::vector<mmo::net::PlayerGridState> players;
        std::vector<mmo::net::MapObjectState> map_objects;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            std::map<socket_t, SessionAuth>::const_iterator self_it = session_auth_.find(sessions[i]);
            if (self_it != session_auth_.end() && self_it->second.logged_in) {
                self_floor = self_it->second.floor;
                EnsureSessionMapLocked(sessions[i]);
            }
            players = BuildSelfPlayerStateLocked(sessions[i]);
            map_objects = BuildMapObjectsLocked(sessions[i], self_floor);
        }

        mmo::net::FrameUpdateNtf ntf;
        ntf.set_frame_id(frame_id);
        for (size_t j = 0; j < inputs.size(); ++j) {
            if (inputs[j].fd != sessions[i]) {
                continue;
            }
            mmo::net::FramePlayerInput* pb_input = ntf.add_inputs();
            pb_input->set_player_id(static_cast<uint32_t>(inputs[j].user_id));
            pb_input->set_input_bits(inputs[j].input_bits);
        }
        for (size_t j = 0; j < players.size(); ++j) {
            mmo::net::PlayerGridState* out = ntf.add_players();
            out->set_user_id(players[j].user_id());
            out->set_x(players[j].x());
            out->set_y(players[j].y());
            out->set_floor(players[j].floor());
            out->set_name(players[j].name());
            out->set_hp(players[j].hp());
            out->set_atk(players[j].atk());
            out->set_def(players[j].def());
            out->set_level(players[j].level());
            out->set_exp(players[j].exp());
            out->set_has_key(players[j].has_key());
        }
        for (size_t j = 0; j < map_objects.size(); ++j) {
            mmo::net::MapObjectState* out = ntf.add_map_objects();
            out->set_x(map_objects[j].x());
            out->set_y(map_objects[j].y());
            out->set_floor(map_objects[j].floor());
            out->set_type(map_objects[j].type());
            out->set_monster_name(map_objects[j].monster_name());
            out->set_monster_hp(map_objects[j].monster_hp());
            out->set_monster_atk(map_objects[j].monster_atk());
            out->set_monster_def(map_objects[j].monster_def());
            out->set_monster_level(map_objects[j].monster_level());
            out->set_monster_exp(map_objects[j].monster_exp());
        }
        std::string payload;
        if (!ntf.SerializeToString(&payload)) {
            continue;
        }
        SendEnvelope(sessions[i], kMsgFrameUpdateNtf, payload);
    }
}

bool NetworkServer::AssignSpawnPositionLocked(socket_t fd) {
    std::map<socket_t, SessionAuth>::iterator self_it = session_auth_.find(fd);
    if (self_it == session_auth_.end()) {
        return false;
    }
    return AssignSpawnPositionOnFloorLocked(fd, self_it->second.floor);
}

bool NetworkServer::AssignSpawnPositionOnFloorLocked(socket_t fd, int floor) {
    std::map<socket_t, SessionAuth>::iterator self_it = session_auth_.find(fd);
    if (self_it == session_auth_.end()) {
        return false;
    }
    const std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsLocked(fd);
    if (!floors || floors->find(floor) == floors->end()) {
        return false;
    }

    uint32_t respawn_x = 0;
    uint32_t respawn_y = 0;
    if (FindRespawnPositionOnFloorLocked(fd, floor, &respawn_x, &respawn_y) &&
        !IsCellOccupiedLocked(respawn_x, respawn_y, floor, fd) &&
        !IsMapBlockedForSpawnLocked(fd, respawn_x, respawn_y, floor)) {
        self_it->second.grid_x = respawn_x;
        self_it->second.grid_y = respawn_y;
        self_it->second.floor = floor;
        self_it->second.has_grid_pos = true;
        return true;
    }

    std::vector<std::pair<uint32_t, uint32_t> > free_cells;
    free_cells.reserve(kGridSize * kGridSize);
    for (uint32_t y = 0; y < kGridSize; ++y) {
        for (uint32_t x = 0; x < kGridSize; ++x) {
            if (!IsCellOccupiedLocked(x, y, floor, fd) && !IsMapBlockedForSpawnLocked(fd, x, y, floor)) {
                free_cells.push_back(std::make_pair(x, y));
            }
        }
    }
    if (free_cells.empty()) {
        return false;
    }

    static std::mt19937 rng(static_cast<uint32_t>(std::time(NULL)));
    std::uniform_int_distribution<size_t> dist(0, free_cells.size() - 1);
    const std::pair<uint32_t, uint32_t>& pos = free_cells[dist(rng)];
    self_it->second.grid_x = pos.first;
    self_it->second.grid_y = pos.second;
    self_it->second.floor = floor;
    self_it->second.has_grid_pos = true;
    return true;
}

bool NetworkServer::FindRespawnPositionOnFloorLocked(socket_t fd, int floor, uint32_t* out_x, uint32_t* out_y) const {
    const std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsLocked(fd);
    if (!floors) {
        return false;
    }
    std::map<int, std::vector<std::vector<MapTile> > >::const_iterator floor_it = floors->find(floor);
    if (floor_it == floors->end()) {
        return false;
    }
    for (uint32_t y = 0; y < kGridSize; ++y) {
        for (uint32_t x = 0; x < kGridSize; ++x) {
            if (floor_it->second[y][x].type == kTileRespawn) {
                if (out_x) *out_x = x;
                if (out_y) *out_y = y;
                return true;
            }
        }
    }
    return false;
}

bool NetworkServer::ApplyMoveLocked(socket_t fd, uint32_t input_bits) {
    std::map<socket_t, SessionAuth>::iterator it = session_auth_.find(fd);
    if (it == session_auth_.end()) {
        Logger::Instance().Info("move rejected: session missing");
        return false;
    }
    if (!it->second.logged_in) {
        Logger::Instance().Info("move rejected: not logged in");
        return false;
    }
    if (!it->second.has_grid_pos) {
        Logger::Instance().Info("move rejected: missing spawn pos");
        return false;
    }
    if (input_bits == 0) {
        return true;
    }

    const uint64_t user_id = it->second.user_id;
    const uint32_t cur_x = it->second.grid_x;
    const uint32_t cur_y = it->second.grid_y;
    int next_x = 0;
    int next_y = 0;
    if (!movement_service::ResolveNextGridPos(
            input_bits, it->second.grid_x, it->second.grid_y, kGridSize, &next_x, &next_y)) {
        std::ostringstream os;
        os << "move rejected: invalid input or out of bounds fd=" << fd
           << " user_id=" << user_id
           << " cur=(" << cur_x << "," << cur_y << ")"
           << " input_bits=" << input_bits;
        Logger::Instance().Info(os.str());
        return false;
    }

    if (IsCellOccupiedLocked(static_cast<uint32_t>(next_x), static_cast<uint32_t>(next_y), it->second.floor, fd)) {
        std::ostringstream os;
        os << "move rejected: target occupied fd=" << fd
           << " user_id=" << user_id
           << " cur=(" << cur_x << "," << cur_y << ")"
           << " target=(" << next_x << "," << next_y << ")"
           << " input_bits=" << input_bits;
        Logger::Instance().Info(os.str());
        return false;
    }

    // Monster tile triggers battle mode instead of direct movement.
    {
        std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsMutableLocked(fd);
        if (floors) {
            std::map<int, std::vector<std::vector<MapTile> > >::iterator floor_it = floors->find(it->second.floor);
            if (floor_it != floors->end()) {
                MapTile& tile = floor_it->second[static_cast<uint32_t>(next_y)][static_cast<uint32_t>(next_x)];
                if (tile.type == kTileMonster) {
                    if (!StartBattleLocked(fd, &it->second,
                                           static_cast<uint32_t>(next_x),
                                           static_cast<uint32_t>(next_y))) {
                        Logger::Instance().Info("move rejected: failed to start battle");
                        return false;
                    }
                    return true;
                }
            }
        }
    }

    const int before_floor = it->second.floor;
    std::string reject_reason;
    if (!TryHandleMapInteractionLocked(fd,
                                       &it->second,
                                       static_cast<uint32_t>(next_x),
                                       static_cast<uint32_t>(next_y),
                                       &reject_reason)) {
        std::ostringstream os;
        os << "move rejected: " << reject_reason
           << " fd=" << fd
           << " user_id=" << user_id
           << " cur=(" << cur_x << "," << cur_y << ")"
           << " target=(" << next_x << "," << next_y << ")"
           << " input_bits=" << input_bits;
        Logger::Instance().Info(os.str());
        return false;
    }
    if (it->second.floor != before_floor) {
        return true;
    }

    it->second.grid_x = static_cast<uint32_t>(next_x);
    it->second.grid_y = static_cast<uint32_t>(next_y);
    return true;
}

bool NetworkServer::IsCellOccupiedLocked(uint32_t x, uint32_t y, int floor, socket_t ignore_fd) const {
    (void)x;
    (void)y;
    (void)floor;
    (void)ignore_fd;
    // Requirement change: players can overlap on the same grid cell.
    return false;
}

bool NetworkServer::LoadMapConfig() {
    std::string json;
    std::string map_err;
    if (!EnsureAndReadTextFile(kMapConfigFile, BuildDefaultMapJson(), &json, &map_err)) {
        Logger::Instance().Error(std::string("failed to load map config: ") + map_err);
        return false;
    }
    map_template_.clear();
    const std::vector<std::string> floor_objs = ExtractTopLevelObjectsInArrayAtKey(json, "floors");
    if (floor_objs.empty()) {
        map_template_[kDefaultStartFloor] = std::vector<std::vector<MapTile> >(
            kGridSize, std::vector<MapTile>(kGridSize));
        for (uint32_t y = 0; y < kGridSize; ++y) {
            for (uint32_t x = 0; x < kGridSize; ++x) {
                MapTile& t = map_template_[kDefaultStartFloor][y][x];
                t.type = kTileEmpty;
                t.monster_name = "Monster";
                t.monster_hp = 100;
                t.monster_atk = 20;
                t.monster_def = 10;
                t.monster_level = 1;
                t.monster_exp = 30;
            }
        }
        const std::vector<std::string> tile_objs = ExtractTopLevelObjectsInArrayAtKey(json, "tiles");
        for (size_t i = 0; i < tile_objs.size(); ++i) {
            int x = 0;
            int y = 0;
            std::string type;
            if (!ParseJsonInt(tile_objs[i], "x", &x) ||
                !ParseJsonInt(tile_objs[i], "y", &y) ||
                !ParseJsonString(tile_objs[i], "type", &type)) {
                continue;
            }
            if (x < 0 || x >= static_cast<int>(kGridSize) || y < 0 || y >= static_cast<int>(kGridSize)) {
                continue;
            }
            MapTile& tile = map_template_[kDefaultStartFloor][y][x];
            tile.type = kTileEmpty;
            tile.monster_name = "Monster";
            tile.monster_hp = 100;
            tile.monster_atk = 20;
            tile.monster_def = 10;
            tile.monster_level = 1;
            tile.monster_exp = 30;
            if (type == "wall") tile.type = kTileWall;
            else if (type == "door_locked") tile.type = kTileDoorLocked;
            else if (type == "key") tile.type = kTileKey;
            else if (type == "chest") tile.type = kTileChest;
            else if (type == "stair_up") tile.type = kTileStairUp;
            else if (type == "stair_down") tile.type = kTileStairDown;
            else if (type == "respawn") tile.type = kTileRespawn;
            else if (type == "bonfire") tile.type = kTileBonfire;
            else if (type == "monster") {
                tile.type = kTileMonster;
            }
        }
        return true;
    }

    for (size_t f = 0; f < floor_objs.size(); ++f) {
        int floor_no = kDefaultStartFloor;
        if (!ParseJsonInt(floor_objs[f], "floor", &floor_no)) {
            floor_no = kDefaultStartFloor + static_cast<int>(f);
        }
        std::vector<std::vector<MapTile> > grid(kGridSize, std::vector<MapTile>(kGridSize));
        for (uint32_t y = 0; y < kGridSize; ++y) {
            for (uint32_t x = 0; x < kGridSize; ++x) {
                grid[y][x].type = kTileEmpty;
                grid[y][x].monster_name = "Monster";
                grid[y][x].monster_hp = 100;
                grid[y][x].monster_atk = 20;
                grid[y][x].monster_def = 10;
                grid[y][x].monster_level = 1;
                grid[y][x].monster_exp = 30;
            }
        }
        const std::vector<std::string> tile_objs = ExtractTopLevelObjectsInArrayAtKey(floor_objs[f], "tiles");
        for (size_t i = 0; i < tile_objs.size(); ++i) {
            int x = 0;
            int y = 0;
            std::string type;
            if (!ParseJsonInt(tile_objs[i], "x", &x) ||
                !ParseJsonInt(tile_objs[i], "y", &y) ||
                !ParseJsonString(tile_objs[i], "type", &type)) {
                continue;
            }
            if (x < 0 || x >= static_cast<int>(kGridSize) || y < 0 || y >= static_cast<int>(kGridSize)) {
                continue;
            }
            MapTile& tile = grid[y][x];
            if (type == "wall") tile.type = kTileWall;
            else if (type == "door_locked") tile.type = kTileDoorLocked;
            else if (type == "key") tile.type = kTileKey;
            else if (type == "chest") tile.type = kTileChest;
            else if (type == "stair_up") tile.type = kTileStairUp;
            else if (type == "stair_down") tile.type = kTileStairDown;
            else if (type == "respawn") tile.type = kTileRespawn;
            else if (type == "bonfire") tile.type = kTileBonfire;
            else if (type == "monster") {
                tile.type = kTileMonster;
                std::string monster_name;
                int hp = 100;
                int atk = 20;
                int def = 10;
                int level = 1;
                int exp = 30;
                if (ParseJsonString(tile_objs[i], "name", &monster_name)) tile.monster_name = monster_name;
                if (ParseJsonInt(tile_objs[i], "hp", &hp)) tile.monster_hp = static_cast<uint32_t>(hp < 0 ? 0 : hp);
                if (ParseJsonInt(tile_objs[i], "atk", &atk)) tile.monster_atk = static_cast<uint32_t>(atk < 0 ? 0 : atk);
                if (ParseJsonInt(tile_objs[i], "def", &def)) tile.monster_def = static_cast<uint32_t>(def < 0 ? 0 : def);
                if (ParseJsonInt(tile_objs[i], "level", &level)) tile.monster_level = static_cast<uint32_t>(level < 0 ? 0 : level);
                if (ParseJsonInt(tile_objs[i], "exp", &exp)) tile.monster_exp = static_cast<uint64_t>(exp < 0 ? 0 : exp);
            }
        }
        map_template_[floor_no] = grid;
    }

    if (map_template_.find(kDefaultStartFloor) == map_template_.end()) {
        map_template_[kDefaultStartFloor] = std::vector<std::vector<MapTile> >(
            kGridSize, std::vector<MapTile>(kGridSize));
        for (uint32_t y = 0; y < kGridSize; ++y) {
            for (uint32_t x = 0; x < kGridSize; ++x) {
                MapTile& t = map_template_[kDefaultStartFloor][y][x];
                t.type = kTileEmpty;
                t.monster_name = "Monster";
                t.monster_hp = 100;
                t.monster_atk = 20;
                t.monster_def = 10;
                t.monster_level = 1;
                t.monster_exp = 30;
            }
        }
    }
    return true;
}

bool NetworkServer::IsMapBlockedForSpawnLocked(socket_t fd, uint32_t x, uint32_t y, int floor) const {
    if (x >= kGridSize || y >= kGridSize) {
        return true;
    }
    const std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsLocked(fd);
    if (!floors) {
        return true;
    }
    std::map<int, std::vector<std::vector<MapTile> > >::const_iterator it = floors->find(floor);
    if (it == floors->end()) {
        return true;
    }
    const MapTileType t = it->second[y][x].type;
    return t == kTileWall || t == kTileDoorLocked || t == kTileMonster || t == kTileChest;
}

bool NetworkServer::TryHandleMapInteractionLocked(socket_t fd,
                                                  SessionAuth* auth,
                                                  uint32_t x,
                                                  uint32_t y,
                                                  std::string* reject_reason) {
    if (!auth || x >= kGridSize || y >= kGridSize) {
        if (reject_reason) *reject_reason = "invalid move target";
        return false;
    }
    std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsMutableLocked(fd);
    if (!floors) {
        if (reject_reason) *reject_reason = "session map missing";
        return false;
    }
    std::map<int, std::vector<std::vector<MapTile> > >::iterator floor_it = floors->find(auth->floor);
    if (floor_it == floors->end()) {
        if (reject_reason) *reject_reason = "floor not found";
        return false;
    }
    MapTile& tile = floor_it->second[y][x];
    if (tile.type == kTileEmpty) {
        return true;
    }
    if (tile.type == kTileWall) {
        if (reject_reason) *reject_reason = "wall blocked";
        return false;
    }
    if (tile.type == kTileDoorLocked) {
        if (!auth->has_key) {
            if (reject_reason) *reject_reason = "door locked, key required";
            return false;
        }
        auth->has_key = false;
        tile.type = kTileEmpty;
        return true;
    }
    if (tile.type == kTileKey) {
        auth->has_key = true;
        tile.type = kTileEmpty;
        return true;
    }
    if (tile.type == kTileMonster) {
        if (reject_reason) *reject_reason = "monster blocked";
        return false;
    }
    if (tile.type == kTileChest) {
        if (reject_reason) *reject_reason = "chest blocked";
        return false;
    }
    if (tile.type == kTileBonfire) {
        // Bonfire is passable and restores HP to born-config max.
        auth->hp = init_hp_;
        return true;
    }
    if (tile.type == kTileStairUp) {
        return ResolveFloorTransitionLocked(fd, auth, auth->floor + 1, kTileStairUp, x, y, reject_reason);
    }
    if (tile.type == kTileStairDown) {
        return ResolveFloorTransitionLocked(fd, auth, auth->floor - 1, kTileStairDown, x, y, reject_reason);
    }
    return true;
}

bool NetworkServer::ResolveFloorTransitionLocked(socket_t fd,
                                                 SessionAuth* auth,
                                                 int target_floor,
                                                 MapTileType from_stair_type,
                                                 uint32_t from_x,
                                                 uint32_t from_y,
                                                 std::string* reject_reason) {
    if (!auth) {
        if (reject_reason) *reject_reason = "invalid auth";
        return false;
    }
    const std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsLocked(fd);
    if (!floors || floors->find(target_floor) == floors->end()) {
        if (reject_reason) *reject_reason = "target floor not exist";
        return false;
    }
    const MapTileType target_stair_type = (from_stair_type == kTileStairUp) ? kTileStairDown : kTileStairUp;
    std::map<int, std::vector<std::vector<MapTile> > >::const_iterator floor_it = floors->find(target_floor);
    const std::vector<std::vector<MapTile> >& target_map = floor_it->second;

    std::vector<std::pair<uint32_t, uint32_t> > stair_candidates;
    for (uint32_t y = 0; y < kGridSize; ++y) {
        for (uint32_t x = 0; x < kGridSize; ++x) {
            if (target_map[y][x].type == target_stair_type) {
                stair_candidates.push_back(std::make_pair(x, y));
            }
        }
    }

    std::pair<uint32_t, uint32_t> pos(0, 0);
    bool found_pos = false;
    if (!stair_candidates.empty()) {
        // Prefer same coordinate mapping: N floor stair_up(x,y) -> N+1 floor stair_down(x,y).
        for (size_t i = 0; i < stair_candidates.size(); ++i) {
            if (stair_candidates[i].first == from_x && stair_candidates[i].second == from_y) {
                pos = stair_candidates[i];
                found_pos = true;
                break;
            }
        }
        if (!found_pos) {
            pos = stair_candidates[0];
            found_pos = true;
        }
    }

    if (!found_pos) {
        // Fallback: if no matching opposite stair exists, pick any free cell.
        std::vector<std::pair<uint32_t, uint32_t> > free_cells;
        for (uint32_t y = 0; y < kGridSize; ++y) {
            for (uint32_t x = 0; x < kGridSize; ++x) {
                if (!IsCellOccupiedLocked(x, y, target_floor, fd) &&
                    !IsMapBlockedForSpawnLocked(fd, x, y, target_floor)) {
                    free_cells.push_back(std::make_pair(x, y));
                }
            }
        }
        if (free_cells.empty()) {
            if (reject_reason) *reject_reason = "target floor full";
            return false;
        }
        static std::mt19937 rng2(static_cast<uint32_t>(std::time(NULL)) + 77);
        std::uniform_int_distribution<size_t> dist2(0, free_cells.size() - 1);
        pos = free_cells[dist2(rng2)];
    }

    if (IsCellOccupiedLocked(pos.first, pos.second, target_floor, fd)) {
        if (reject_reason) *reject_reason = "target stair occupied";
        return false;
    }

    auth->floor = target_floor;
    auth->grid_x = pos.first;
    auth->grid_y = pos.second;
    auth->has_grid_pos = true;
    if (reject_reason) *reject_reason = "";
    return true;
}

void NetworkServer::EnsureSessionMapLocked(socket_t fd) const {
    if (session_maps_.find(fd) == session_maps_.end()) {
        session_maps_[fd] = map_template_;
    }
}

void NetworkServer::ResetSessionMapLocked(socket_t fd) {
    session_maps_[fd] = map_template_;
}

const std::map<int, std::vector<std::vector<NetworkServer::MapTile> > >* NetworkServer::SessionFloorsLocked(socket_t fd) const {
    std::map<socket_t, std::map<int, std::vector<std::vector<NetworkServer::MapTile> > > >::const_iterator it = session_maps_.find(fd);
    if (it == session_maps_.end()) {
        return NULL;
    }
    return &it->second;
}

std::map<int, std::vector<std::vector<NetworkServer::MapTile> > >* NetworkServer::SessionFloorsMutableLocked(socket_t fd) {
    EnsureSessionMapLocked(fd);
    return &session_maps_[fd];
}

std::vector<mmo::net::MapObjectState> NetworkServer::BuildMapObjectsLocked(socket_t fd, int floor) const {
    std::vector<mmo::net::MapObjectState> objects;
    const std::map<int, std::vector<std::vector<MapTile> > >* floors = SessionFloorsLocked(fd);
    if (!floors) {
        return objects;
    }
    std::map<int, std::vector<std::vector<MapTile> > >::const_iterator fit = floors->find(floor);
    if (fit == floors->end()) {
        return objects;
    }
    const int floor_id = fit->first;
    for (uint32_t y = 0; y < kGridSize; ++y) {
        for (uint32_t x = 0; x < kGridSize; ++x) {
            const MapTile& tile = fit->second[y][x];
            if (tile.type == kTileEmpty) {
                continue;
            }
            mmo::net::MapObjectState obj;
            obj.set_x(x);
            obj.set_y(y);
            obj.set_floor(floor_id);
            if (tile.type == kTileWall) obj.set_type("wall");
            else if (tile.type == kTileDoorLocked) obj.set_type("door_locked");
            else if (tile.type == kTileKey) obj.set_type("key");
            else if (tile.type == kTileMonster) obj.set_type("monster");
            else if (tile.type == kTileChest) obj.set_type("chest");
            else if (tile.type == kTileStairUp) obj.set_type("stair_up");
            else if (tile.type == kTileStairDown) obj.set_type("stair_down");
            else if (tile.type == kTileRespawn) obj.set_type("respawn");
            else if (tile.type == kTileBonfire) obj.set_type("bonfire");
            else obj.set_type("empty");
            if (tile.type == kTileMonster) {
                obj.set_monster_name(tile.monster_name);
                obj.set_monster_hp(tile.monster_hp);
                obj.set_monster_atk(tile.monster_atk);
                obj.set_monster_def(tile.monster_def);
                obj.set_monster_level(tile.monster_level);
                obj.set_monster_exp(tile.monster_exp);
            }
            objects.push_back(obj);
        }
    }
    return objects;
}

void NetworkServer::FillPlayerGridStateFromAuth(const SessionAuth& auth, mmo::net::PlayerGridState* state) const {
    state->set_user_id(auth.user_id);
    state->set_x(auth.grid_x);
    state->set_y(auth.grid_y);
    state->set_floor(auth.floor);
    state->set_name(auth.name);
    state->set_hp(auth.hp);
    state->set_atk(auth.atk);
    state->set_def(auth.def);
    state->set_level(auth.level);
    state->set_exp(auth.exp);
    state->set_has_key(auth.has_key);
    state->set_move_time_limit_ms(auth.move_time_limit_ms);
}

std::vector<mmo::net::PlayerGridState> NetworkServer::BuildPlayerStatesLocked(int floor) const {
    std::vector<mmo::net::PlayerGridState> players;
    for (std::map<socket_t, SessionAuth>::const_iterator it = session_auth_.begin();
         it != session_auth_.end();
         ++it) {
        if (!it->second.logged_in || !it->second.has_grid_pos || it->second.floor != floor) {
            continue;
        }
        mmo::net::PlayerGridState state;
        FillPlayerGridStateFromAuth(it->second, &state);
        players.push_back(state);
    }
    return players;
}

std::vector<mmo::net::PlayerGridState> NetworkServer::BuildSelfPlayerStateLocked(socket_t fd) const {
    std::vector<mmo::net::PlayerGridState> players;
    std::map<socket_t, SessionAuth>::const_iterator it = session_auth_.find(fd);
    if (it == session_auth_.end() || !it->second.logged_in || !it->second.has_grid_pos) {
        return players;
    }
    mmo::net::PlayerGridState state;
    FillPlayerGridStateFromAuth(it->second, &state);
    players.push_back(state);
    return players;
}

void NetworkServer::SessionAuthToProfileLocked(const SessionAuth& auth, MongoAuthStore::PlayerProfile* profile) const {
    if (!profile) {
        return;
    }
    profile->name = auth.name;
    profile->hp = auth.hp;
    profile->atk = auth.atk;
    profile->def = auth.def;
    profile->level = auth.level;
    profile->exp = auth.exp;
    profile->grid_x = auth.grid_x;
    profile->grid_y = auth.grid_y;
    profile->floor = auth.floor;
    profile->has_grid_pos = auth.has_grid_pos;
}

void NetworkServer::PersistSessionPositionLocked(socket_t fd) {
    std::map<socket_t, SessionAuth>::const_iterator auth_it = session_auth_.find(fd);
    if (auth_it == session_auth_.end() || !auth_it->second.logged_in || !auth_it->second.has_grid_pos) {
        return;
    }
    if (!auth_store_) {
        return;
    }
    MongoAuthStore::PlayerProfile profile;
    SessionAuthToProfileLocked(auth_it->second, &profile);
    std::string err;
    if (!auth_store_->UpdatePlayerProfile(auth_it->second.user_id, profile, &err)) {
        Logger::Instance().Error("save player position failed: " + err);
    }
}
