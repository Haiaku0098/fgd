#include "launcher.h"
#include "mapper.h"
#include <stdio.h>
#include <string.h>

#define PAGE "/vshplugin.ps3mapi"
#define MODULE KM_DIR "km_mapper.sprx"
#define CAPACITY 49152
static char reply[CAPACITY];

#ifdef __PPU__
#include <net/net.h>
#include <sys/time.h>

/* webMAN on this console only. No listener, redirects or user-supplied paths. */
static int local_page(const char *path) {
    int fd = netSocket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) return 0;
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_len = sizeof(addr);
    addr.sin_addr.s_addr = INADDR_LOOPBACK; /* PPU is big endian. */
    addr.sin_port = 80;
    struct timeval tv = {1, 0};
    int ok = 0;
    if (netSetSockOpt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) ||
        netSetSockOpt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv))) goto done;
    if (netConnect(fd, (struct sockaddr *)&addr, sizeof(addr))) goto done;
    char request[240];
    int n = snprintf(request, sizeof(request),
                     "GET %s HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n", path);
    if (n <= 0 || n >= (int)sizeof(request) || netSend(fd, request, n, 0) != n) goto done;
    int used = 0;
    for (int i = 0; i < 64 && used < CAPACITY-1; ++i) {
        int count = netRecv(fd, reply+used, CAPACITY-1-used, 0);
        if (count <= 0) break;
        used += count;
        reply[used] = 0;
        if (strstr(reply, "</html>")) break;
    }
    ok = used > 12 && !strncmp(reply, "HTTP/1.", 7) && !strncmp(reply+8, " 200", 4);
done:
    netClose(fd);
    return ok;
}
#else
int test_local_webman(const char *path, char *out, unsigned capacity);
static int local_page(const char *path) { return test_local_webman(path, reply, CAPACITY); }
#endif

/* Only accept an explicitly empty, non-reserved row from the VSH manager.
   A matching datalist option alone does not mean the module is loaded. */
static int free_slot(void) {
    const char *table = strstr(reply, "VSH Plugins");
    if (!table) return -1;
    char *end = strstr((char *)table, "</table>");
    char *options = strstr((char *)table, "<datalist");
    if (options && (!end || options < end)) end = options;
    if (!end) return -1;
    *end = 0;
    if (strstr(table, "km_mapper.sprx") || strstr(table, ">km_mapper<")) return -2;
    for (int slot = 6; slot >= 1; --slot) {
        char field[80];
        snprintf(field, sizeof(field), "name=\"load_slot\" type=\"hidden\" value=\"%d\"", slot);
        if (strstr(table, field)) return slot;
    }
    return 0;
}

static const char *request_plugin(void) {
    if (!local_page(PAGE)) return "webMAN tidak merespons. Periksa webMAN MOD dan PS3MAPI.";
    int slot = free_slot();
    if (slot == -2) return "Plugin sudah dimuat. Keluar ke XMB lalu buka game.";
    if (slot <= 0) return "Slot kosong tidak terdeteksi. Periksa menu VSH Plugins di webMAN.";
    char path[160];
    snprintf(path, sizeof(path), PAGE "?load_slot=%d&prx=" MODULE, slot);
    if (local_page(path) && free_slot() == -2)
        return "Plugin dimuat. Keluar ke XMB lalu buka game.";
    if (local_page(PAGE) && free_slot() == -2)
        return "Plugin dimuat. Keluar ke XMB lalu buka game.";
    return "Belum terkonfirmasi. Periksa VSH Plugins atau km_mapper.log.";
}

const char *launch_game_mapper(void) {
#ifdef __PPU__
    if (netInitialize() != 0) return "Jaringan lokal belum siap. Gunakan VSH Plugins di webMAN.";
#endif
    const char *result = request_plugin();
#ifdef __PPU__
    netDeinitialize();
#endif
    return result;
}
