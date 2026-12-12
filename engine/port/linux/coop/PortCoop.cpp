// Entrance of the SA:COOP network layer in our engine. Nothing here touches the game: it only proves the layer is linked.
#include <cstdio>
#include <cstdlib>

#include "common/config/version/Version.h"
#include "enet/enet.h"

extern "C" const char *PortCoopInfo()
{
    static char text[96];
    snprintf(text, sizeof(text), "coop: network layer linked, protocol %u, ENet %d.%d.%d",
             (unsigned)coop::kProtocolVersion, ENET_VERSION_MAJOR, ENET_VERSION_MINOR, ENET_VERSION_PATCH);
    return text;
}

// ------------------------------------------------------------------------------------------------------------------
// The client of the two-phone co-op (our engine on both): one thread, serviced by the game each frame (PortCoopPump).
// The host phone runs the server inside the game (embed) and joins it through 127.0.0.1 like any other player.
// Only G_PLAYER_ONFOOT is sent and read for now; the rest of the protocol is ignored (the server relays it untouched).
#include <string>
#include <vector>

#include "app/embed/Embed.h"
#include "common/api/net/Net.h"
#include "common/api/protocol/PlayerWire.h"
#include "common/api/protocol/Protocol.h"
#include "common/lib/log/Log.h"
#include "common/lib/util/Util.h"

namespace {
using namespace coop;
using namespace coop::proto;

struct Remote {
    int id = -1;
    std::string name;
    bool hasState = false;
    WireOnFoot s;
    uint32_t stamp = 0;  // the local clock when it arrived (ms)
};

ENetHost *g_host = nullptr;
ENetPeer *g_peer = nullptr;
bool g_isHost = false, g_serverUp = false;
int g_state = 0;  // 0 idle, 1 connecting, 2 joined, 3 failed
int g_myId = -1;
std::string g_name, g_token, g_status = "";
std::vector<Remote> g_remotes;
int g_sentStatus = -1;
uint32_t g_lastSend = 0, g_connectAt = 0;

uint32_t Now()
{
    return (uint32_t)(enet_time_get());
}

Remote *Find(int id, bool create)
{
    for (auto &r : g_remotes)
        if (r.id == id)
            return &r;
    if (!create)
        return nullptr;
    g_remotes.push_back(Remote());
    g_remotes.back().id = id;
    return &g_remotes.back();
}

void Fail(const std::string &why)
{
    g_state = 3;
    g_status = why;
    LOGW("co-op: %s", why.c_str());
}

void SendHello()
{
    Hello h;
    h.protocol = kProtocolVersion;
    h.version = COOP_VERSION_STR;
    h.name = g_name;
    h.hostToken = g_isHost ? g_token : "";
    h.exeSize = kSupportedExeSize;
    Writer w(C_HELLO);
    h.Write(w);
    net::Send(g_peer, CH_RELIABLE, w);
}

void OnPacket(const uint8_t *d, size_t n)
{
    if (n < 1)
        return;
    uint8_t id = d[0];
    Reader r(d + 1, n - 1);
    switch (id) {
    case S_WELCOME: {
        Welcome w;
        if (!w.Read(r))
            return;
        g_myId = w.yourId;
        g_state = 2;
        g_status = "connected";
        for (auto &p : w.players)
            Find(p.id, true)->name = p.name;
        LOGI("co-op: joined as player %d, %d other(s)", g_myId, (int)w.players.size());
        break;
    }
    case S_REJECT: {
        std::string a = r.Str(200), b = r.Str(200);
        Fail("rejected: " + (b.empty() ? a : b));
        break;
    }
    case S_KICKED: {
        std::string a = r.Str(200), b = r.Str(200);
        Fail("kicked: " + (b.empty() ? a : b));
        break;
    }
    case S_PLAYER_JOIN: {
        int pid = r.U8();
        std::string name = r.Str(64);
        if (r.Ok() && pid != g_myId)
            Find(pid, true)->name = name;
        break;
    }
    case S_PLAYER_LEAVE: {
        int pid = r.U8();
        for (size_t i = 0; i < g_remotes.size(); i++)
            if (g_remotes[i].id == pid) {
                g_remotes.erase(g_remotes.begin() + i);
                break;
            }
        break;
    }
    case G_PLAYER_ONFOOT: {  // [id][sender][WireOnFoot]
        int sender = r.U8();
        WireOnFoot s;
        if (!s.Read(r) || sender == g_myId)
            return;
        Remote *p = Find(sender, true);
        p->s = s;
        p->hasState = true;
        p->stamp = Now();
        break;
    }
    default:
        break;
    }
}
}  // namespace

extern "C" int PortCoopBegin(int host, const char *addr, int port, const char *name, const char *dataDir, int maxPlayers)
{
    g_isHost = host != 0;
    g_name = (name && *name) ? name : "CJ";
    g_remotes.clear();
    g_myId = -1;
    g_sentStatus = -1;
    g_status = "connecting";
    if (!net::Init()) {
        Fail("network init failed");
        return 0;
    }
    std::string target = addr ? addr : "";
    if (g_isHost) {
        std::string dir = dataDir ? dataDir : "";
        if (!dir.empty() && dir.back() != '/')
            dir += '/';
        log::Open(Utf8ToWide(dir + "coop.log"));
        server::embed::Options o;
        o.dataDir = dir;
        o.name = g_name + "'s game";
        o.hostName = g_name;
        g_token = "pt" + std::to_string((unsigned)enet_time_get()) + std::to_string((unsigned)rand());
        o.hostToken = g_token.substr(0, 30);
        g_token = o.hostToken;
        o.port = (uint16_t)port;
        o.maxPlayers = maxPlayers < 2 ? 2 : (maxPlayers > 4 ? 4 : maxPlayers);
        o.internet = false;
        if (!server::embed::Start(o)) {
            Fail("the server did not start (port in use?)");
            return 0;
        }
        g_serverUp = true;
        target = "127.0.0.1";
    }
    g_host = enet_host_create(nullptr, 1, CH_COUNT, 0, 0);
    if (!g_host) {
        Fail("enet_host_create failed");
        return 0;
    }
    net::Limit(g_host);
    enet_host_compress_with_range_coder(g_host);
    g_host->mtu = net::kPhoneMtu;
    ENetAddress a;
    if (enet_address_set_host(&a, target.c_str()) != 0) {
        Fail("bad address: " + target);
        return 0;
    }
    a.port = (uint16_t)port;
    g_peer = enet_host_connect(g_host, &a, CH_COUNT, 0);
    if (!g_peer) {
        Fail("could not start the connection");
        return 0;
    }
    enet_peer_timeout(g_peer, 0, 15000, 20000);
    g_state = 1;
    g_connectAt = Now();
    return 1;
}

extern "C" void PortCoopEnd()
{
    if (g_peer) {
        enet_peer_disconnect_now(g_peer, 0);
        g_peer = nullptr;
    }
    if (g_host) {
        enet_host_flush(g_host);
        enet_host_destroy(g_host);
        g_host = nullptr;
    }
    if (g_serverUp) {
        server::embed::Stop();
        g_serverUp = false;
    }
    g_state = 0;
    g_remotes.clear();
}

// Service the connection; ingame: the player exists and the game runs. Returns the state (0 idle, 1 connecting, 2 joined, 3 failed)
extern "C" int PortCoopPump(int ingame)
{
    if (!g_host)
        return g_state;
    ENetEvent ev;
    int guard = 0;
    while (g_host && enet_host_service(g_host, &ev, 0) > 0 && guard++ < 200) {
        if (ev.type == ENET_EVENT_TYPE_CONNECT) {
            SendHello();
        } else if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
            OnPacket(ev.packet->data, ev.packet->dataLength);
            enet_packet_destroy(ev.packet);
        } else if (ev.type == ENET_EVENT_TYPE_DISCONNECT) {
            if (g_state != 3)
                Fail("disconnected from the server");
            g_peer = nullptr;
        }
    }
    if (g_state == 1 && Now() - g_connectAt > 12000)
        Fail("no answer from the server (is the address right and the host's game running?)");
    if (g_state == 2) {
        int st = ingame ? STATUS_INGAME : STATUS_LOADING;
        if (st != g_sentStatus && g_peer) {
            Writer w(C_STATUS);
            w.U8((uint8_t)st);
            net::Send(g_peer, CH_RELIABLE, w);
            g_sentStatus = st;
        }
    }
    return g_state;
}

// st: x y z vx vy vz heading; iv: health armour weapon ammo flags moveState area lx ly
extern "C" void PortCoopSend(const float *st, const int *iv)
{
    if (g_state != 2 || !g_peer)
        return;
    uint32_t t = Now();
    if (t - g_lastSend < 50)
        return;
    g_lastSend = t;
    WireOnFoot s;
    s.time = t;
    s.pos = Vec3{st[0], st[1], st[2]};
    s.vel = Vec3{st[3], st[4], st[5]};
    s.rotation = st[6];
    s.aimRotation = st[6];
    s.health = (uint8_t)iv[0];
    s.armour = (uint8_t)iv[1];
    s.weapon = (uint8_t)iv[2];
    s.ammo = (uint16_t)iv[3];
    s.flags = (uint8_t)iv[4];
    s.moveState = (uint8_t)iv[5];
    s.area = (int8_t)iv[6];
    s.pad.lx = (int8_t)iv[7];
    s.pad.ly = (int8_t)iv[8];
    Writer w(G_PLAYER_ONFOOT);
    s.Write(w);
    net::Send(g_peer, CH_STATE, w);
}

extern "C" int PortCoopRemoteCount()
{
    return (int)g_remotes.size();
}

// false when there is none at this index or it has sent nothing yet
extern "C" int PortCoopRemote(int index, int *id, char *name, int nameSize, float *st, int *iv, unsigned *ageMs)
{
    if (index < 0 || index >= (int)g_remotes.size() || !g_remotes[index].hasState)
        return 0;
    const Remote &r = g_remotes[index];
    *id = r.id;
    snprintf(name, nameSize, "%s", r.name.c_str());
    st[0] = r.s.pos.x; st[1] = r.s.pos.y; st[2] = r.s.pos.z;
    st[3] = r.s.vel.x; st[4] = r.s.vel.y; st[5] = r.s.vel.z;
    st[6] = r.s.rotation;
    iv[0] = r.s.health; iv[1] = r.s.armour; iv[2] = r.s.weapon; iv[3] = r.s.ammo; iv[4] = r.s.flags;
    iv[5] = r.s.moveState; iv[6] = r.s.area; iv[7] = r.s.pad.lx; iv[8] = r.s.pad.ly;
    *ageMs = Now() - r.stamp;
    return 1;
}

extern "C" const char *PortCoopStatus()
{
    return g_status.c_str();
}
