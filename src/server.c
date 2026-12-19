#include "chronodrift.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static char *read_file_all(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz < 0) {
        fclose(fp);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(fp);
        return NULL;
    }
    size_t n = fread(buf, 1, (size_t)sz, fp);
    buf[n] = '\0';
    fclose(fp);
    if (out_len) *out_len = n;
    return buf;
}

static void send_http(int fd, const char *status, const char *ctype,
                      const char *body, size_t body_len) {
    char header[512];
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-store\r\n"
        "Connection: close\r\n\r\n",
        status, ctype, body_len);
    send(fd, header, (size_t)hlen, 0);
    if (body && body_len > 0) send(fd, body, body_len, 0);
}

static void serve_static(int fd, const char *path, const char *ctype) {
    size_t len = 0;
    char *data = read_file_all(path, &len);
    if (!data) {
        const char *msg = "Not found";
        send_http(fd, "404 Not Found", "text/plain", msg, strlen(msg));
        return;
    }
    send_http(fd, "200 OK", ctype, data, len);
    free(data);
}

static uint32_t parse_query_u32(const char *path, const char *key, uint32_t def) {
    char pat[32];
    snprintf(pat, sizeof(pat), "%s=", key);
    const char *p = strstr(path, pat);
    if (!p) return def;
    return (uint32_t)strtoul(p + strlen(pat), NULL, 10);
}

int cd_run_server(int port) {
    static CdGame game;
    static char json_buf[65536];
    cd_init(&game, 0);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("socket");
        return 1;
    }
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((uint16_t)port);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(srv);
        return 1;
    }
    if (listen(srv, 16) < 0) {
        perror("listen");
        close(srv);
        return 1;
    }

    printf("CHRONODRIFT C99 server running at http://127.0.0.1:%d\n", port);
    fflush(stdout);

    for (;;) {
        int cli = accept(srv, NULL, NULL);
        if (cli < 0) continue;

        char req[4096];
        ssize_t n = recv(cli, req, sizeof(req) - 1, 0);
        if (n <= 0) {
            close(cli);
            continue;
        }
        req[n] = '\0';

        char method[16] = {0};
        char path[256] = {0};
        sscanf(req, "%15s %255s", method, path);

        if (strncmp(path, "/api/state", 10) == 0) {
            int jlen = cd_serialize_state_json(&game, json_buf, sizeof(json_buf));
            send_http(cli, "200 OK", "application/json", json_buf, (size_t)jlen);
        } else if (strncmp(path, "/api/step", 9) == 0) {
            uint32_t mask = parse_query_u32(path, "in", 0);
            int steps = (int)parse_query_u32(path, "n", 1);
            if (steps < 1) steps = 1;
            if (steps > 4) steps = 4;
            for (int i = 0; i < steps; i++) cd_step(&game, mask);
            int jlen = cd_serialize_state_json(&game, json_buf, sizeof(json_buf));
            send_http(cli, "200 OK", "application/json", json_buf, (size_t)jlen);
        } else if (strncmp(path, "/api/level", 10) == 0) {
            int lvl = (int)parse_query_u32(path, "id", 0);
            cd_init(&game, lvl);
            int jlen = cd_serialize_state_json(&game, json_buf, sizeof(json_buf));
            send_http(cli, "200 OK", "application/json", json_buf, (size_t)jlen);
        } else if (strncmp(path, "/api/reset", 10) == 0) {
            cd_reset(&game);
            int jlen = cd_serialize_state_json(&game, json_buf, sizeof(json_buf));
            send_http(cli, "200 OK", "application/json", json_buf, (size_t)jlen);
        } else if (strcmp(path, "/style.css") == 0) {
            serve_static(cli, "web/style.css", "text/css; charset=utf-8");
        } else if (strcmp(path, "/app.js") == 0) {
            serve_static(cli, "web/app.js", "application/javascript; charset=utf-8");
        } else {
            serve_static(cli, "web/index.html", "text/html; charset=utf-8");
        }

        close(cli);
    }

    close(srv);
    return 0;
}
