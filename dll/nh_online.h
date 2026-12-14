/* v88 Online-Hub Schritt 1 (Wunsch 14.12.: "Online Spieler werden angezeigt und haben alle ihren Spielernamen wie beim
   NPC; wenn sie die Pose-Taste druecken ist ueber ihnen das Symbol"). Entscheidungen: alle Spieler mit Mod sichtbar
   (Steam-Freunde zuerst), bis 100 Spieler je Server (= Steam-Lobby), spaeter mehrere Server; nur Steam.

   Ablauf (alles ueber die flache Steam-API aus steam_api64.dll, die das Spiel ohnehin laedt; Ergebnisse per Abfrage
   ISteamUtils::GetAPICallResult statt Rueckrufen):
   - Hub-Lobby: zuerst Steam-Freunde mit Rich Presence "nh_hub" = Lobby (Freund ist im Ninja-Heroes-Hub) -> beitreten;
     sonst Lobby-Liste mit nh_hub = OP_PROTO (weltweit) -> die vollste mit Platz; keine -> eigene anlegen (oeffentlich,
     OP_MAX Plaetze, Lobby-Daten nh_hub/nh_srv). Spieler bleibt in der Lobby, solange er im Hub ist (auch im Laden und
     im Ninja-Battle-Kampf - dann Gebiet OP_AREA_AWAY), Hub verlassen -> Lobby verlassen.
   - Daten: ISteamNetworkingMessages Kanal OP_CH, 10x je Sekunde unzuverlaessig an jedes Lobby-Mitglied: Gebiet, Ort,
     Blick, Bewegung (0 stehen, 1 gehen, 2 rennen, 3 sprinten), Pose (Zustand + Variante), Figur + Kostuem, KP.
   - Anzeige je Mitglied in Konoha: Dateien der Hub-Figur laden (Modell bzw. Kostuem-Modell, Stehen, Gehen, Rennen,
     Sprint, Kampfdatei fuer die Pose - dieselben wie die eigene Hub-Figur), Darsteller "nhop<NN>" anlegen, weich
     nachziehen, Animation je Bewegung/Pose; bei Pose die Revolution-Blase der Herausforderer ueber dem Kopf;
     Namensschild (Steam-Name) fuer die naechsten OP_NAMES Spieler (eigene Filme nh_nameop<NN>). */
#include <stdbool.h>
#define OP_PROTO       "1"
#define OP_MAX         100       /* Spieler je Server (Lobby) */
#define OP_CH          4711      /* Nachrichten-Kanal */
#define OP_SEND_FR     6         /* alle 6 Bilder senden (~10/s) */
#define OP_TIMEOUT_FR  (6 * 60)  /* 6 s ohne Daten -> Figur weg */
#define OP_LOADING_MAX 3         /* gleichzeitig ladende Figuren */
#define OP_LOAD_WAIT   (20 * 60)
#define OP_NAMES       16        /* Namensschilder (je eigener Film) */
#define OP_AREA_AWAY   255       /* Laden der anderen / Kampf / Menue: nicht in Konoha zeigen */
#define OP_SNAP_CM     800.0f    /* weiter weg -> springen statt ziehen */
#define OP_FOLLOW      0.25f
#define OP_RETRY_FR    (10 * 60)
#define OP_CALL_WAIT   (20 * 60)
#define OP_NP_PATH_FMT "data/ui/flash/FLASH_PLAT/xcmn_subtitle/nh_nameop%02d.swf"

/* ---------------- Steam (flache API) ---------------- */
typedef struct { uint8_t b[136]; } OpIdent; /* SteamNetworkingIdentity */
typedef struct {
    int ok, tried, fails, next;
    void *mm, *ut, *fr, *us, *nm, *nu;
    uint64_t (*RequestLobbyList)(void *);
    void (*AddStringFilter)(void *, const char *, const char *, int);
    void (*AddDistanceFilter)(void *, int);
    void (*AddCountFilter)(void *, int);
    uint64_t (*GetLobbyByIndex)(void *, int);
    uint64_t (*CreateLobby)(void *, int, int);
    uint64_t (*JoinLobby)(void *, uint64_t);
    void (*LeaveLobby)(void *, uint64_t);
    bool (*SetLobbyData)(void *, uint64_t, const char *, const char *);
    const char *(*GetLobbyData)(void *, uint64_t, const char *);
    int (*GetNumMembers)(void *, uint64_t);
    uint64_t (*GetMember)(void *, uint64_t, int);
    int (*GetMemberLimit)(void *, uint64_t);
    bool (*IsCallDone)(void *, uint64_t, bool *);
    bool (*GetCallResult)(void *, uint64_t, void *, int, int, bool *);
    const char *(*GetFriendName)(void *, uint64_t);
    bool (*SetRichPresence)(void *, const char *, const char *);
    const char *(*GetFriendRP)(void *, uint64_t, const char *);
    int (*GetFriendCount)(void *, int);
    uint64_t (*GetFriendByIndex)(void *, int, int);
    uint64_t (*GetSteamID)(void *);
    int (*Send)(void *, const OpIdent *, const void *, uint32_t, int, int);
    int (*Receive)(void *, int, void **, int);
    bool (*Accept)(void *, const OpIdent *);
    bool (*Close)(void *, const OpIdent *);
    void (*IdentSet)(OpIdent *, uint64_t);
    uint64_t (*IdentGet)(const void *);
    void (*MsgRelease)(void *);
    void (*InitRelay)(void *);
} OpSteam;
static OpSteam g_ops;
static FARPROC (*g_op_resolve)(const char *) = NULL; /* nur Offline-Test: nachgebautes Steam */
static FARPROC op_proc(const char *n) {
    if (g_op_resolve) return g_op_resolve(n);
    HMODULE h = GetModuleHandleA("steam_api64.dll");
    return h ? GetProcAddress(h, n) : NULL;
}
static int op_frame_now(void);
static int op_bind(void) {
    if (g_ops.ok) return 1;
    if (g_ops.tried && op_frame_now() < g_ops.next) return 0; /* v88: alle 10 s neu versuchen */
    g_ops.tried = 1;
    g_ops.next = op_frame_now() + 600;
    int miss = 0;
    const char *first = NULL;
#define OPF(field, name) do { *(FARPROC *)&g_ops.field = op_proc("SteamAPI_" name); if (!g_ops.field) { miss++; if (!first) first = name; } } while (0)
    void *(*get)(void);
#define OPI(field, name) do { *(FARPROC *)&get = op_proc("SteamAPI_" name); g_ops.field = get ? get() : NULL; if (!g_ops.field) { miss++; if (!first) first = name; } } while (0)
    OPI(mm, "SteamMatchmaking_v009");
    OPI(ut, "SteamUtils_v010");
    OPI(fr, "SteamFriends_v017");
    OPI(us, "SteamUser_v023");
    OPI(nm, "SteamNetworkingMessages_SteamAPI_v002");
    OPI(nu, "SteamNetworkingUtils_SteamAPI_v004");
    OPF(RequestLobbyList, "ISteamMatchmaking_RequestLobbyList");
    OPF(AddStringFilter, "ISteamMatchmaking_AddRequestLobbyListStringFilter");
    OPF(AddDistanceFilter, "ISteamMatchmaking_AddRequestLobbyListDistanceFilter");
    OPF(AddCountFilter, "ISteamMatchmaking_AddRequestLobbyListResultCountFilter");
    OPF(GetLobbyByIndex, "ISteamMatchmaking_GetLobbyByIndex");
    OPF(CreateLobby, "ISteamMatchmaking_CreateLobby");
    OPF(JoinLobby, "ISteamMatchmaking_JoinLobby");
    OPF(LeaveLobby, "ISteamMatchmaking_LeaveLobby");
    OPF(SetLobbyData, "ISteamMatchmaking_SetLobbyData");
    OPF(GetLobbyData, "ISteamMatchmaking_GetLobbyData");
    OPF(GetNumMembers, "ISteamMatchmaking_GetNumLobbyMembers");
    OPF(GetMember, "ISteamMatchmaking_GetLobbyMemberByIndex");
    OPF(GetMemberLimit, "ISteamMatchmaking_GetLobbyMemberLimit");
    OPF(IsCallDone, "ISteamUtils_IsAPICallCompleted");
    OPF(GetCallResult, "ISteamUtils_GetAPICallResult");
    OPF(GetFriendName, "ISteamFriends_GetFriendPersonaName");
    OPF(SetRichPresence, "ISteamFriends_SetRichPresence");
    OPF(GetFriendRP, "ISteamFriends_GetFriendRichPresence");
    OPF(GetFriendCount, "ISteamFriends_GetFriendCount");
    OPF(GetFriendByIndex, "ISteamFriends_GetFriendByIndex");
    OPF(GetSteamID, "ISteamUser_GetSteamID");
    OPF(Send, "ISteamNetworkingMessages_SendMessageToUser");
    OPF(Receive, "ISteamNetworkingMessages_ReceiveMessagesOnChannel");
    OPF(Accept, "ISteamNetworkingMessages_AcceptSessionWithUser");
    OPF(Close, "ISteamNetworkingMessages_CloseSessionWithUser");
    OPF(IdentSet, "SteamNetworkingIdentity_SetSteamID64");
    OPF(IdentGet, "SteamNetworkingIdentity_GetSteamID64");
    OPF(MsgRelease, "SteamNetworkingMessage_t_Release");
    OPF(InitRelay, "ISteamNetworkingUtils_InitRelayNetworkAccess");
#undef OPF
#undef OPI
    g_ops.ok = !miss;
    if (g_ops.ok) g_ops.InitRelay(g_ops.nu);
    if (g_ops.ok || g_ops.fails++ < 3)
        mlog("Online: Steam %s (%d fehlend%s%s)", g_ops.ok ? "bereit" : "NICHT bereit - neuer Versuch in 10 s", miss,
             first ? ", z. B. " : "", first ? first : "");
    return g_ops.ok;
}

/* ---------------- Nachricht ---------------- */
#define OP_MAGIC 0x3150484eu /* "NHP1" */
enum { OPM_POS = 1 };
#pragma pack(push, 1)
typedef struct {
    uint32_t magic;
    uint8_t type, area, move, pose;   /* pose: 0 aus, 1 Pose, 2 Halten */
    uint8_t pose_var, rank;
    uint16_t seq;
    int16_t chara, costume;
    float x, y, z, yaw;
    int32_t kp;
} OpPos;
#pragma pack(pop)

/* ---------------- Spieler ---------------- */
enum { OPA_NONE = 0, OPA_LOAD, OPA_READY, OPA_LIVE, OPA_GONE };
static const char *const OPA_NAMES[] = {"keine", "laedt", "bereit", "sichtbar", "weg"};
typedef struct {
    uint64_t id;
    int used, seen_member, has_pos, logged_pos;
    char name[64];
    int last_rx;                 /* Bild der letzten Nachricht */
    OpPos p;                     /* zuletzt empfangen */
    /* Anzeige */
    int av, av_wait, av_tries;
    char code[8], model[8], file[48], chunk[16];
    char path[6][48];
    int npath;
    float x, y, z, yaw;
    int cur_move, cur_pose, cur_var, pose_t;
    int icon_made;
    float head[3];
    /* Namensschild */
    int np;                      /* -1 kein, sonst Film-Nr. */
} OpPeer;
enum { OPL_OFF = 0, OPL_SEARCH, OPL_LIST, OPL_CREATE, OPL_JOIN, OPL_IN, OPL_WAIT };
static const char *const OPL_NAMES[] = {"aus", "sucht", "Liste", "legt an", "tritt bei", "drin", "wartet"};
static struct {
    int st, frame, t, want, logged;
    uint64_t me, lobby, call, bad, target;
    int send_t, members_t, srv;
    uint16_t seq;
    OpPeer peer[OP_MAX];
    int n_live, n_loading;
    /* Namensschilder */
    struct { uint8_t *ui; int state, tries, peer, frames; float half; } np[OP_NAMES];
    int rx_n, tx_n, rx_bad;
} g_onl;

static void op_ident(OpIdent *id, uint64_t sid) { memset(id, 0, sizeof *id); g_ops.IdentSet(id, sid); }
static OpPeer *op_find(uint64_t id) {
    for (int i = 0; i < OP_MAX; i++) if (g_onl.peer[i].used && g_onl.peer[i].id == id) return &g_onl.peer[i];
    return NULL;
}
static int op_index(const OpPeer *p) { return (int)(p - g_onl.peer); }
static void op_cast_name(const OpPeer *p, char *out, size_t n) { snprintf(out, n, "nhop%02d", op_index(p)); }

/* Figur-ID/Kostuem -> Kuerzel + Modell (wie nh_pick_hub_demo) */
static int op_char(int chara, int costume, char code[8], char model[8]) {
    const char *c = NULL, *m = NULL;
    for (int i = 0; i < NH_HUB_CHAR_N; i++) if (nh_hub_chars[i].id == chara) c = nh_hub_chars[i].code;
    if (!c) return 0;
    for (int i = 0; costume > 0 && i < NH_COSTUME_N; i++)
        if (nh_costume[i].chara == chara && nh_costume[i].costume == costume) m = nh_costume[i].model;
    snprintf(code, 8, "%s", c);
    snprintf(model, 8, "%s", m ? m : c);
    return 1;
}
static const NhMotion *op_motion(const char *code) {
    for (int i = 0; i < NH_MOTION_N; i++) if (!strcmp(nh_motion[i].code, code)) return &nh_motion[i];
    return NULL;
}
/* Datei wird von etwas anderem gebraucht (eigene Hub-Figur, Herausforderer, anderer Online-Spieler) -> nicht entladen */
static int op_path_shared(const OpPeer *self, const char *path) {
    char own[48];
    snprintf(own, sizeof own, "%sbod1", g_hub_code);
    if (strstr(path, g_hub_code) || strstr(path, own)) return 1;
    for (int k = 0; k < NB_MAX; k++)
        if (g_nbs[k].npath && g_nbs[k].code[0] && strstr(path, g_nbs[k].code)) return 1;
    for (int i = 0; i < OP_MAX; i++) {
        const OpPeer *o = &g_onl.peer[i];
        if (o == self || !o->used || !o->npath) continue;
        for (int k = 0; k < o->npath; k++) if (!strcmp(o->path[k], path)) return 1;
    }
    return 0;
}
static int op_code_used(const char *c) { /* fuer die Herausforderer-Wahl */
    for (int i = 0; i < OP_MAX; i++) if (g_onl.peer[i].used && g_onl.peer[i].npath && !strcmp(g_onl.peer[i].code, c)) return 1;
    return 0;
}
static void op_np_release(OpPeer *p);
static void op_icon(OpPeer *p, int on);
static void op_av_remove(OpPeer *p, const char *why) {
    char cn[16];
    op_cast_name(p, cn, sizeof cn);
    op_icon(p, 0);
    op_np_release(p);
    if (p->av == OPA_LIVE) ((void (*)(const char *))(g_base + RVA_DELETE_CAST))(cn);
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    int un = 0;
    if (p->npath && rm) {
        int fl = xf_flag();
        for (int k = 0; k < p->npath; k++)
            if (!op_path_shared(p, p->path[k])) {
                ((void (*)(void *, const char *, int))(g_base + RVA_XF_UNLOAD))(*(void **)(rm + 8), p->path[k], fl);
                un++;
            }
    }
    if (p->av != OPA_NONE)
        mlog("Online: %s (%s) %s - %s, %d Dateien entladen", p->name, p->code, OPA_NAMES[p->av], why, un);
    if (p->av == OPA_LOAD) g_onl.n_loading--;
    p->npath = 0; p->av = OPA_NONE; p->av_wait = 0; p->cur_move = -1; p->cur_pose = -1;
}
static void op_peer_drop(OpPeer *p, const char *why) {
    if (!p->used) return;
    op_av_remove(p, why);
    if (g_ops.ok) { OpIdent id; op_ident(&id, p->id); g_ops.Close(g_ops.nm, &id); }
    mlog("Online: %s verlassen (%s)", p->name, why);
    memset(p, 0, sizeof *p);
    p->np = -1;
}
static void op_leave(const char *why) {
    for (int i = 0; i < OP_MAX; i++) if (g_onl.peer[i].used) op_peer_drop(&g_onl.peer[i], why);
    if (g_onl.lobby && g_ops.ok) {
        g_ops.LeaveLobby(g_ops.mm, g_onl.lobby);
        g_ops.SetRichPresence(g_ops.fr, "nh_hub", "");
        mlog("Online: Lobby %llx verlassen (%s) - gesendet %d, empfangen %d (%d ungueltig)", (unsigned long long)g_onl.lobby,
             why, g_onl.tx_n, g_onl.rx_n, g_onl.rx_bad);
    }
    g_onl.lobby = 0; g_onl.st = OPL_OFF; g_onl.call = 0; g_onl.t = 0;
}

/* ---------------- Lobby ---------------- */
static int op_friend_lobby(uint64_t *out) {
    int n = g_ops.GetFriendCount(g_ops.fr, 4 /* k_EFriendFlagImmediate */);
    for (int i = 0; i < n; i++) {
        uint64_t f = g_ops.GetFriendByIndex(g_ops.fr, i, 4);
        const char *v = g_ops.GetFriendRP(g_ops.fr, f, "nh_hub");
        if (!v || !*v) continue;
        uint64_t l = strtoull(v, NULL, 10);
        if (l && l != g_onl.bad) {
            *out = l;
            mlog("Online: Freund %s ist im Hub (Lobby %llx)", g_ops.GetFriendName(g_ops.fr, f), (unsigned long long)l);
            return 1;
        }
    }
    return 0;
}
static int op_call_done(void *buf, int size, int cb) {
    bool failed = false;
    if (!g_ops.IsCallDone(g_ops.ut, g_onl.call, &failed)) {
        if (++g_onl.t >= OP_CALL_WAIT) { mlog("Online: Steam-Antwort %d kam nach 20 s nicht", cb); return -1; }
        return 0;
    }
    memset(buf, 0, (size_t)size);
    if (failed || !g_ops.GetCallResult(g_ops.ut, g_onl.call, buf, size, cb, &failed) || failed) {
        mlog("Online: Steam-Antwort %d fehlgeschlagen", cb);
        return -1;
    }
    return 1;
}
static void op_join(uint64_t l) {
    g_onl.target = l;
    g_onl.call = g_ops.JoinLobby(g_ops.mm, l);
    g_onl.st = OPL_JOIN; g_onl.t = 0;
    mlog("Online: trete Lobby %llx bei", (unsigned long long)l);
}
static void op_fail(const char *why) {
    mlog("Online: %s - neuer Versuch in 10 s", why);
    g_onl.st = OPL_WAIT; g_onl.t = OP_RETRY_FR; g_onl.call = 0;
}
static void op_entered(uint64_t l, int created) {
    char v[32];
    g_onl.lobby = l; g_onl.st = OPL_IN; g_onl.members_t = 0; g_onl.send_t = 0;
    if (created) {
        g_ops.SetLobbyData(g_ops.mm, l, "nh_hub", OP_PROTO);
        g_ops.SetLobbyData(g_ops.mm, l, "nh_srv", "1");
    }
    const char *s = g_ops.GetLobbyData(g_ops.mm, l, "nh_srv");
    g_onl.srv = s && *s ? atoi(s) : 1;
    snprintf(v, sizeof v, "%llu", (unsigned long long)l);
    g_ops.SetRichPresence(g_ops.fr, "nh_hub", v);
    mlog("Online: im Server %d (Lobby %llx, %s), %d Spieler", g_onl.srv, (unsigned long long)l, created ? "neu angelegt" : "beigetreten",
         g_ops.GetNumMembers(g_ops.mm, l));
}
static void op_lobby_step(void) {
    switch (g_onl.st) {
    case OPL_WAIT:
        if (--g_onl.t <= 0) g_onl.st = OPL_SEARCH;
        break;
    case OPL_SEARCH: {
        uint64_t l = 0;
        if (!g_onl.me) g_onl.me = g_ops.GetSteamID(g_ops.us);
        if (op_friend_lobby(&l)) { op_join(l); break; }
        g_ops.AddStringFilter(g_ops.mm, "nh_hub", OP_PROTO, 0 /* gleich */);
        g_ops.AddDistanceFilter(g_ops.mm, 3 /* weltweit */);
        g_ops.AddCountFilter(g_ops.mm, 50);
        g_onl.call = g_ops.RequestLobbyList(g_ops.mm);
        g_onl.st = OPL_LIST; g_onl.t = 0;
        mlog("Online: suche Hub-Server (ich %llx)", (unsigned long long)g_onl.me);
        break;
    }
    case OPL_LIST: {
        uint32_t cnt = 0;
        int r = op_call_done(&cnt, 4, 510 /* LobbyMatchList_t */);
        if (r < 0) { op_fail("Liste fehlgeschlagen"); break; }
        if (!r) break;
        uint64_t best = 0;
        int best_n = -1;
        for (uint32_t i = 0; i < cnt; i++) {
            uint64_t l = g_ops.GetLobbyByIndex(g_ops.mm, (int)i);
            int n = g_ops.GetNumMembers(g_ops.mm, l), lim = g_ops.GetMemberLimit(g_ops.mm, l);
            if (lim <= 0 || lim > OP_MAX) lim = OP_MAX;
            if (l && l != g_onl.bad && n < lim && n > best_n) { best = l; best_n = n; }
        }
        mlog("Online: %u Hub-Server gefunden%s", cnt, best ? "" : " - lege einen an");
        if (best) { op_join(best); break; }
        g_onl.call = g_ops.CreateLobby(g_ops.mm, 2 /* oeffentlich */, OP_MAX);
        g_onl.st = OPL_CREATE; g_onl.t = 0;
        break;
    }
    case OPL_CREATE: {
        struct { int32_t result; int32_t pad; uint64_t lobby; } c; /* LobbyCreated_t */
        int r = op_call_done(&c, sizeof c, 513);
        if (r < 0 || (r && (c.result != 1 || !c.lobby))) { op_fail("Anlegen fehlgeschlagen"); break; }
        if (r) op_entered(c.lobby, 1);
        break;
    }
    case OPL_JOIN: {
        struct { uint64_t lobby; uint32_t perms; uint8_t locked; uint8_t pad[3]; uint32_t response; uint32_t pad2; } e; /* LobbyEnter_t */
        int r = op_call_done(&e, sizeof e, 504);
        if (r < 0 || (r && e.response != 1)) {
            g_onl.bad = g_onl.target;
            op_fail(r < 0 ? "Beitritt fehlgeschlagen" : "Beitritt abgelehnt (voll?)");
            break;
        }
        if (r) op_entered(e.lobby, 0);
        break;
    }
    }
}
/* Mitglieder abgleichen (alle 30 Bilder): neue anlegen + Sitzung annehmen, Gegangene entfernen */
static void op_members(void) {
    if (--g_onl.members_t > 0) return;
    g_onl.members_t = 30;
    for (int i = 0; i < OP_MAX; i++) g_onl.peer[i].seen_member = 0;
    int n = g_ops.GetNumMembers(g_ops.mm, g_onl.lobby);
    for (int k = 0; k < n && k < OP_MAX; k++) {
        uint64_t m = g_ops.GetMember(g_ops.mm, g_onl.lobby, k);
        if (!m || m == g_onl.me) continue;
        OpPeer *p = op_find(m);
        if (!p) {
            for (int i = 0; i < OP_MAX && !p; i++) if (!g_onl.peer[i].used) p = &g_onl.peer[i];
            if (!p) break;
            memset(p, 0, sizeof *p);
            p->used = 1; p->id = m; p->np = -1; p->cur_move = -1; p->cur_pose = -1; p->last_rx = g_onl.frame;
            OpIdent id;
            op_ident(&id, m);
            g_ops.Accept(g_ops.nm, &id);
            mlog("Online: Spieler %llx kam dazu", (unsigned long long)m);
        }
        p->seen_member = 1;
        const char *nm = g_ops.GetFriendName(g_ops.fr, m);
        if (nm && *nm && strcmp(nm, "[unknown]") && strcmp(p->name, nm)) {
            snprintf(p->name, sizeof p->name, "%s", nm);
        }
        if (!p->name[0]) snprintf(p->name, sizeof p->name, "Spieler");
    }
    for (int i = 0; i < OP_MAX; i++)
        if (g_onl.peer[i].used && !g_onl.peer[i].seen_member) op_peer_drop(&g_onl.peer[i], "nicht mehr im Server");
}

/* ---------------- Senden / Empfangen ---------------- */
static void op_send(int in_konoha) {
    if (--g_onl.send_t > 0) return;
    g_onl.send_t = OP_SEND_FR;
    OpPos m;
    memset(&m, 0, sizeof m);
    m.magic = OP_MAGIC; m.type = OPM_POS;
    m.area = in_konoha ? AREA_KONOHA : OP_AREA_AWAY;
    m.move = (uint8_t)(g_fl.moving & 3);
    m.pose = (uint8_t)g_pose.st; m.pose_var = (uint8_t)g_pose.var;
    m.rank = (uint8_t)nb_rank_of_kp(g_kp);
    m.seq = ++g_onl.seq;
    m.chara = (int16_t)g_hub_chara; m.costume = (int16_t)g_hub_costume;
    m.x = g_fl.x; m.y = g_fl.y; m.z = g_fl.z; m.yaw = g_fl.yaw; m.kp = g_kp;
    for (int i = 0; i < OP_MAX; i++) {
        OpPeer *p = &g_onl.peer[i];
        if (!p->used) continue;
        OpIdent id;
        op_ident(&id, p->id);
        g_ops.Send(g_ops.nm, &id, &m, sizeof m, 1 | 32 /* unzuverlaessig, sofort, Sitzung neu starten */, OP_CH);
        g_onl.tx_n++;
    }
}
static void op_receive(void) {
    void *msgs[32];
    for (int round = 0; round < 8; round++) {
        int n = g_ops.Receive(g_ops.nm, OP_CH, msgs, 32);
        if (n <= 0) break;
        for (int i = 0; i < n; i++) {
            uint8_t *msg = msgs[i];
            void *data = *(void **)msg;
            int size = *(int *)(msg + 8);
            uint64_t from = g_ops.IdentGet(msg + 16);
            OpPeer *p = op_find(from);
            OpPos m;
            if (p && size == (int)sizeof m && data) {
                memcpy(&m, data, sizeof m);
                if (m.magic == OP_MAGIC && m.type == OPM_POS && ((int16_t)(m.seq - p->p.seq) > 0 || !p->has_pos)) {
                    p->p = m; p->has_pos = 1; p->last_rx = g_onl.frame;
                    g_onl.rx_n++;
                    if (!p->logged_pos++)
                        mlog("Online: erste Daten von %s - Figur %d Kostuem %d, Gebiet %d, bei (%.0f, %.0f, %.0f)", p->name,
                             m.chara, m.costume, m.area, m.x, m.y, m.z);
                }
            } else
                g_onl.rx_bad++;
            g_ops.MsgRelease(msg);
        }
    }
}

/* ---------------- Anzeige ---------------- */
static int op_av_files(OpPeer *p) {
    const NhMotion *mo = op_motion(p->code);
    p->npath = 0;
    snprintf(p->file, sizeof p->file, "data/spc/%sbod1.xfbin", p->model);
    snprintf(p->chunk, sizeof p->chunk, "%sbod1", p->model);
    snprintf(p->path[p->npath++], sizeof p->path[0], "%s", p->file);
    snprintf(p->path[p->npath++], sizeof p->path[0], "data/rpg/%sbod1r.xfbin", p->code);
    snprintf(p->path[p->npath++], sizeof p->path[0], "data/rpg/nh_%srun.xfbin", p->code);
    snprintf(p->path[p->npath++], sizeof p->path[0], "data/spc/%sbod1c.xfbin", p->code);
    if (mo) {
        snprintf(p->path[p->npath++], sizeof p->path[0], "%s", mo->walk_file);
        snprintf(p->path[p->npath++], sizeof p->path[0], "%s", mo->spr_file);
    }
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (!rm) { p->npath = 0; return 0; }
    for (int k = 0; k < p->npath; k++)
        ((void (*)(void *, const char *, int, int))(g_base + RVA_XF_LOAD))(*(void **)(rm + 8), p->path[k], 2, 1);
    return 1;
}
static int op_av_loaded(OpPeer *p) {
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (!rm) return 0;
    for (int k = 0; k < p->npath; k++)
        if (!((int (*)(void *, const char *))(g_base + RVA_RES_IS_LOADED))(*(void **)(rm + 8), p->path[k])) return 0;
    return 1;
}
static void op_motion_play(OpPeer *p, const char *file, const char *anm, int blend) {
    char cn[16];
    op_cast_name(p, cn, sizeof cn);
    ((void (*)(const char *, const char *, const char *, int64_t))(g_base + RVA_CAST_MOTION))(cn, file, anm, blend);
}
static void op_anim(OpPeer *p) {
    char anm[32], file[48];
    int mv = p->p.move, pose = p->p.pose, var = p->p.pose_var == 2 ? 2 : 1;
    if (pose) {
        int w = pose_find(p->code);
        int len = w < 0 ? 0 : var == 2 ? nh_win[w].w2 : nh_win[w].w1;
        if (len > 0) {
            snprintf(file, sizeof file, "data/spc/%sbod1c.xfbin", p->code);
            if (p->cur_pose <= 0 || p->cur_var != var) { /* neue Pose: Bewegung (winX0), danach Halten (winX1) */
                snprintf(anm, sizeof anm, "%swin%d0", p->code, var);
                op_motion_play(p, file, anm, 6);
                p->pose_t = len * 2; /* Laenge in 30/s -> Spielbilder (60/s) */
                p->cur_pose = 1; p->cur_var = var; p->cur_move = -2;
            } else if (p->pose_t > 0 && --p->pose_t == 0) {
                snprintf(anm, sizeof anm, "%swin%d1", p->code, var);
                op_motion_play(p, file, anm, 6);
            }
            return;
        }
    }
    if (p->cur_pose == 0 && p->cur_move == mv) return;
    const NhMotion *mo = op_motion(p->code);
    if (mv == 1 && mo) { snprintf(anm, sizeof anm, "%s", mo->walk_anm); snprintf(file, sizeof file, "%s", mo->walk_file); }
    else if (mv == 3 && mo) { snprintf(anm, sizeof anm, "%s", mo->spr_anm); snprintf(file, sizeof file, "%s", mo->spr_file); }
    else if (mv) { snprintf(anm, sizeof anm, "%snhrun0", p->code); snprintf(file, sizeof file, "data/rpg/nh_%srun.xfbin", p->code); }
    else { snprintf(anm, sizeof anm, "%snut0", p->code); snprintf(file, sizeof file, "data/rpg/%sbod1r.xfbin", p->code); }
    op_motion_play(p, file, anm, 6);
    p->cur_move = mv; p->cur_pose = 0; p->pose_t = 0;
}
static int op_av_create(OpPeer *p) {
    char cn[16];
    op_cast_name(p, cn, sizeof cn);
    ((void (*)(const char *, const char *, const char *))(g_base + RVA_CAST_CREATE_CHUNK))(cn, p->file, p->chunk);
    if (!nb_cast(cn)) return 0;
    p->x = p->p.x; p->y = p->p.y; p->z = p->p.z; p->yaw = p->p.yaw;
    ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_MOVE))(cn, p->x, p->y, p->z, 0, 0);
    ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_DIR))(cn, 0, 0, p->yaw, 0, 0);
    ((void (*)(const char *, int))(g_base + RVA_CAST_FOOT_FX))(cn, 0);
    p->cur_move = -1; p->cur_pose = -1;
    op_anim(p);
    ((void (*)(const char *))(g_base + RVA_CAST_RESET_DYN))(cn);
    return 1;
}
static void op_av_follow(OpPeer *p) {
    char cn[16];
    op_cast_name(p, cn, sizeof cn);
    float dx = p->p.x - p->x, dy = p->p.y - p->y, dz = p->p.z - p->z;
    if (dx * dx + dy * dy + dz * dz > OP_SNAP_CM * OP_SNAP_CM) { p->x = p->p.x; p->y = p->p.y; p->z = p->p.z; }
    else { p->x += dx * OP_FOLLOW; p->y += dy * OP_FOLLOW; p->z += dz * OP_FOLLOW; }
    p->yaw += fl_angdiff(p->p.yaw, p->yaw) * OP_FOLLOW;
    ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_MOVE))(cn, p->x, p->y, p->z, 0, 0);
    ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_DIR))(cn, 0, 0, p->yaw, 0, 0);
    op_anim(p);
}
/* Revolution-Blase (wie die Herausforderer) ueber dem Kopf, solange der Spieler posiert */
static void op_head(OpPeer *p) {
    char cn[16];
    op_cast_name(p, cn, sizeof cn);
    uint8_t *cast = nb_cast(cn), *m = NULL, *vt = NULL, *fn = NULL;
    float q[3] = {0, 0, 0};
    if (cast && safe_read(cast + 0x70, &m, 8) && m && safe_read(m, &vt, 8) && vt && safe_read(vt + 0xc90, &fn, 8) &&
        fn == g_base + RVA_BONE_POS && ((int (*)(void *, float *, const char *))(g_base + RVA_BONE_POS))(m, q, "head") == 1) {
        float dx = q[0] - p->x, dy = q[1] - p->y, dz = q[2] - p->z;
        if (dx * dx + dy * dy < 150.0f * 150.0f && dz > -30.0f && dz < 260.0f) { memcpy(p->head, q, sizeof q); return; }
    }
    p->head[0] = p->x; p->head[1] = p->y; p->head[2] = p->z + NB_FX_HEAD_FB;
}
static void op_icon(OpPeer *p, int on) {
    char name[24];
    snprintf(name, sizeof name, "nhop%02d_icon", op_index(p));
    if (!on) {
        if (p->icon_made) ((void (*)(const char *))(g_base + RVA_DELETE_ANM))(name);
        p->icon_made = 0;
        return;
    }
    if (!nb_fx_ok()) return;
    float z = p->head[2] + NB_FX_ICON_UP;
    if (!p->icon_made) {
        ((void (*)(const char *, const char *, const char *, float, float, float))(g_base + RVA_ANM_CREATE))(
            name, NB_FX_ICON_FILE, NB_FX_ICON_ANM, p->head[0], p->head[1], z);
        p->icon_made = 1;
        mlog("Online: %s posiert - Symbol an", p->name);
    } else
        ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_POS))(name, p->head[0], p->head[1], z);
    ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_ROT))(name, -90.0f, 90.0f - g_fl.cam_yaw, 0.0f);
}
static void op_avatars(int in_konoha, int hub) {
    g_onl.n_live = 0;
    for (int i = 0; i < OP_MAX; i++) {
        OpPeer *p = &g_onl.peer[i];
        if (!p->used) continue;
        int fresh = p->has_pos && g_onl.frame - p->last_rx < OP_TIMEOUT_FR;
        int want = in_konoha && hub && fresh && p->p.area == AREA_KONOHA;
        if (!want) {
            if (p->av != OPA_NONE)
                op_av_remove(p, !fresh ? "keine Daten" : p->p.area != AREA_KONOHA ? "nicht in Konoha" : "Hub nicht bereit");
            continue;
        }
        switch (p->av) {
        case OPA_NONE:
            if (g_onl.n_loading >= OP_LOADING_MAX || p->av_tries >= 3) break;
            if (!op_char(p->p.chara, p->p.costume, p->code, p->model)) {
                p->av_tries = 3;
                mlog("Online: %s - Figur %d hat keine Hub-Figur", p->name, p->p.chara);
                break;
            }
            if (!op_av_files(p)) break;
            p->av = OPA_LOAD; p->av_wait = 0; g_onl.n_loading++;
            mlog("Online: %s - lade %s (Modell %s, %d Dateien)", p->name, p->code, p->model, p->npath);
            break;
        case OPA_LOAD:
            if (op_av_loaded(p)) { p->av = OPA_READY; g_onl.n_loading--; }
            else if (++p->av_wait >= OP_LOAD_WAIT) { p->av_tries++; op_av_remove(p, "nach 20 s nicht geladen"); }
            break;
        case OPA_READY:
            if (op_av_create(p)) {
                p->av = OPA_LIVE;
                mlog("Online: %s (%s) steht bei (%.0f, %.0f, %.0f)", p->name, p->code, p->x, p->y, p->z);
            } else if (++p->av_tries >= 3) op_av_remove(p, "nicht angelegt");
            break;
        case OPA_LIVE:
            op_av_follow(p);
            op_head(p);
            op_icon(p, p->p.pose != 0);
            g_onl.n_live++;
            break;
        }
    }
}
/* Stage wird gleich geleert (Kampf, Gebietswechsel): Figuren + Dateien weg, Lobby bleibt */
static void op_hide_all(const char *why) {
    for (int i = 0; i < OP_MAX; i++) if (g_onl.peer[i].used && g_onl.peer[i].av != OPA_NONE) op_av_remove(&g_onl.peer[i], why);
}
/* neue Stage (Szenenwechsel): Darsteller/Effekte sind weg -> neu anlegen (Dateien bleiben) */
static void op_scene_reset(void) {
    for (int i = 0; i < OP_MAX; i++) {
        OpPeer *p = &g_onl.peer[i];
        if (p->av == OPA_LIVE) p->av = OPA_READY;
        p->icon_made = 0; p->av_tries = 0;
        p->cur_move = -1; p->cur_pose = -1;
    }
}

/* ---------------- Namensschilder ---------------- */
static void op_np_path(int k, char *out, size_t n) { snprintf(out, n, OP_NP_PATH_FMT, k); }
static void op_np_free(int k) {
    char path[96];
    if (g_onl.np[k].ui) {
        op_np_path(k, path, sizeof path);
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_onl.np[k].ui, path);
        void (**vt)(void *, int) = *(void (***)(void *, int))g_onl.np[k].ui;
        vt[0](g_onl.np[k].ui, 1);
    }
    int pi = g_onl.np[k].peer;
    if (pi > 0 && pi <= OP_MAX && g_onl.peer[pi - 1].np == k) g_onl.peer[pi - 1].np = -1;
    memset(&g_onl.np[k], 0, sizeof g_onl.np[k]);
}
static void op_np_release(OpPeer *p) {
    if (p->np >= 0 && p->np < OP_NAMES) op_np_free(p->np);
    p->np = -1;
}
static void op_np_free_all(void) {
    for (int k = 0; k < OP_NAMES; k++) op_np_free(k);
}
static void op_np_request(void) { /* mit mm_request: Filme vorladen */
    char path[96];
    for (int k = 0; k < OP_NAMES; k++) {
        op_np_path(k, path, sizeof path);
        ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, path, 0);
    }
}
static int op_np_call(int k, const char *fn, GfxVal *a, int n, double *ret) {
    char path[96];
    GfxVal r;
    op_np_path(k, path, sizeof path);
    gv(&r, 0);
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        g_onl.np[k].ui, path, NP_OBJ, fn, &r, a, n);
    int t = r.type & 0x8f, ok = t >= 2 && t <= 6;
    if (ret) *ret = t == 5 ? r.v.d : (t == 3 || t == 4) ? (double)(int32_t)r.v.i : t == 2 ? (double)(r.v.i & 0xff) : -1.0;
    gv_free(&r);
    return ok;
}
static void op_np_step(int menu) {
    if (!g_mm.ok || !g_mm.loader) return;
    /* Schilder an die naechsten Spieler verteilen (innerhalb NP_FAR) */
    for (int i = 0; i < OP_MAX; i++) {
        OpPeer *p = &g_onl.peer[i];
        if (p->np >= 0 && (p->av != OPA_LIVE)) op_np_release(p);
    }
    for (int round = 0; round < OP_NAMES; round++) {
        int free_k = -1;
        for (int k = 0; k < OP_NAMES && free_k < 0; k++) if (!g_onl.np[k].peer && g_onl.np[k].state != 9) free_k = k;
        if (free_k < 0) break;
        OpPeer *best = NULL;
        float bd = NP_FAR * NP_FAR;
        for (int i = 0; i < OP_MAX; i++) {
            OpPeer *p = &g_onl.peer[i];
            if (p->av != OPA_LIVE || p->np >= 0) continue;
            float dx = p->x - g_fl.x, dy = p->y - g_fl.y, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = p; }
        }
        if (!best) break;
        best->np = free_k;
        g_onl.np[free_k].peer = op_index(best) + 1;
        g_onl.np[free_k].state = 0;
    }
    char path[96];
    for (int k = 0; k < OP_NAMES; k++) {
        if (!g_onl.np[k].peer || g_onl.np[k].state == 9) continue;
        OpPeer *p = &g_onl.peer[g_onl.np[k].peer - 1];
        GfxVal a[4];
        op_np_path(k, path, sizeof path);
        if (!g_onl.np[k].ui) {
            if (!((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, path)) {
                if (++g_onl.np[k].tries == 600) mlog("Online: Namensschild %s nach 10 s nicht geladen", path);
                continue;
            }
            uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "nh_online.h", __LINE__);
            if (!ui) { g_onl.np[k].state = 9; continue; }
            memset(ui, 0, 0x60);
            ((void (*)(void *))(g_base + 0x72b060))(ui);
            void *h = NULL;
            ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, path, 1, 4, 0);
            if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
            g_onl.np[k].ui = ui; g_onl.np[k].state = 1; g_onl.np[k].tries = 0;
            g_onl.np[k].half = (float)strlen(p->name) * NP_CHAR_W * 0.5f + NP_PAD;
            continue;
        }
        if (g_onl.np[k].state == 1) {
            void *film = ui_movie(g_onl.np[k].ui, path);
            int ready = 0;
            if (film && ++g_onl.np[k].tries >= 2) {
                GfxVal c;
                gv(&c, 0);
                ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, NP_OBJ);
                ready = gv_isobj(&c);
                gv_free(&c);
            }
            if (!ready) {
                if (g_onl.np[k].tries >= 300) { mlog("Online: Namensschild %d nicht bereit - aus", k); g_onl.np[k].state = 9; }
                continue;
            }
            gv_str(&a[0], p->name);
            op_np_call(k, "SetName", a, 1, NULL);
            g_onl.np[k].state = 2;
            mlog("Online: Namensschild %d fuer %s", k, p->name);
        }
        float pos[3] = {p->head[0], p->head[1], p->head[2] + NB_FX_ICON_UP}, sx = 0, sy = 0;
        float dx = pos[0] - g_fl.tgt[0], dy = pos[1] - g_fl.tgt[1], dist = sqrtf(dx * dx + dy * dy);
        int show = !menu && !g_fl.leaving && dist < NP_FAR && np_project(pos, &sx, &sy);
        float sc = dist > NP_NEAR ? NP_NEAR / dist : 1.0f;
        if (sc < NP_MIN_SC) sc = NP_MIN_SC;
        float gap = p->p.pose ? NP_GAP : -NP_GAP; /* Pose: unter der Blase, sonst ueber dem Kopf */
        gv_num(&a[0], show ? sx : NP_OFF); gv_num(&a[1], show ? sy + gap * sc : NP_OFF);
        gv_num(&a[2], g_onl.np[k].half); gv_num(&a[3], sc);
        op_np_call(k, "Set3Line", a, 4, NULL);
        g_onl.np[k].frames++;
    }
}

static int op_frame_now(void) { return g_onl.frame; }
/* ---------------- je Hub-Bild ---------------- */
static void op_step(int active, int in_konoha) {
    g_onl.frame++;
    if (!active) return;
    if (!op_bind()) return;
    if (g_onl.st == OPL_OFF) { g_onl.st = OPL_SEARCH; g_onl.members_t = 0; }
    if (g_onl.st != OPL_IN) { op_lobby_step(); return; }
    op_members();
    op_receive();
    op_send(in_konoha);
    op_avatars(in_konoha, nb_cast(g_hub_code) != NULL);
    if ((g_onl.frame % (60 * 60)) == 0)
        mlog("Online: Server %d - %d Spieler, %d sichtbar, gesendet %d, empfangen %d", g_onl.srv,
             g_ops.GetNumMembers(g_ops.mm, g_onl.lobby), g_onl.n_live, g_onl.tx_n, g_onl.rx_n);
}
