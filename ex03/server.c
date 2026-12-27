/*
 * Problema 3 - server
 * Serverul cu doua canale: unul de comenzi si unul de date.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <signal.h>

int main(void)
{
          uint16_t cmd_port = 5003;
    uint16_t data_port = 5004;

    /* Evita procesele zombie */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NOCLDWAIT;
    if (sigaction(SIGCHLD, &sa, NULL) < 0)
    {
        perror("Eroare la sigaction");
        return 1;
    }

    int cmd_listen = socket(AF_INET, SOCK_STREAM, 0);
    int data_listen = socket(AF_INET, SOCK_STREAM, 0);
    if (cmd_listen < 0 || data_listen < 0)
    {
        perror("Eroare la socket");
        if (cmd_listen >= 0) close(cmd_listen);
        if (data_listen >= 0) close(data_listen);
        return 1;
    }

    int opt = 1;
    setsockopt(cmd_listen, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(data_listen, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in cmd_addr, data_addr;
    memset(&cmd_addr, 0, sizeof(cmd_addr));
    cmd_addr.sin_family = AF_INET;
    cmd_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    cmd_addr.sin_port = htons(cmd_port);

    memset(&data_addr, 0, sizeof(data_addr));
    data_addr.sin_family = AF_INET;
    data_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    data_addr.sin_port = htons(data_port);

    if (bind(cmd_listen, (struct sockaddr *)&cmd_addr, sizeof(cmd_addr)) < 0 ||
        bind(data_listen, (struct sockaddr *)&data_addr, sizeof(data_addr)) < 0)
    {
        perror("Eroare la bind");
        close(cmd_listen);
        close(data_listen);
        return 1;
    }

    if (listen(cmd_listen, 16) < 0 || listen(data_listen, 16) < 0)
    {
        perror("Eroare la listen");
        close(cmd_listen);
        close(data_listen);
        return 1;
    }

    while (1)
    {
        int cmd_fd = accept(cmd_listen, NULL, NULL);
        if (cmd_fd < 0)
        {
            perror("Eroare la accept (comenzi)");
            break;
        }

        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Eroare la fork");
            close(cmd_fd);
            continue;
        }

        if (pid == 0)
        {
            close(cmd_listen);

            char recv_buf[1024];
            size_t used = 0;
            recv_buf[0] = '\0';

            while (1)
            {
                char *nl = strchr(recv_buf, '\n');
                while (nl == NULL)
                {
                    if (used >= sizeof(recv_buf) - 1)
                    {
                        used = 0;
                        recv_buf[0] = '\0';
                    }
                    ssize_t n = read(cmd_fd, recv_buf + used, sizeof(recv_buf) - 1 - used);
                    if (n <= 0)
                    {
                        goto done_client;
                    }
                    used += (size_t)n;
                    recv_buf[used] = '\0';
                    nl = strchr(recv_buf, '\n');
                }

                *nl = '\0';
                recv_buf[strcspn(recv_buf, "\r")] = '\0';

                char line[512];
                snprintf(line, sizeof(line), "%s", recv_buf);

                size_t rest = used - (size_t)((nl + 1) - recv_buf);
                memmove(recv_buf, nl + 1, rest + 1);
                used = rest;

                char cmd[32] = {0};
                char arg1[256] = {0};
                char arg2[256] = {0};
                sscanf(line, "%31s %255s %255s", cmd, arg1, arg2);

                if (strcmp(cmd, "QUIT") == 0 || strcmp(cmd, "quit") == 0)
                {
                    break;
                }

                char status[256] = "ERR: comanda necunoscuta";

                if (strcmp(cmd, "LIST") == 0)
                {
                    int data_fd = accept(data_listen, NULL, NULL);
                    if (data_fd < 0)
                    {
                        snprintf(status, sizeof(status), "ERR: accept canal date");
                    }
                    else
                    {
                        FILE *ls = popen("ls -1", "r");
                        if (!ls)
                        {
                            snprintf(status, sizeof(status), "ERR: ls esuat");
                        }
                        else
                        {
                            char buf[1024];
                            while (fgets(buf, sizeof(buf), ls) != NULL)
                            {
                                size_t len = strlen(buf);
                                size_t off = 0;
                                while (off < len)
                                {
                                    ssize_t w = write(data_fd, buf + off, len - off);
                                    if (w <= 0) break;
                                    off += (size_t)w;
                                }
                            }
                            pclose(ls);
                            snprintf(status, sizeof(status), "OK: lista trimisa");
                        }
                        close(data_fd);
                    }
                }
                else if (strcmp(cmd, "GET") == 0)
                {
                    int data_fd = accept(data_listen, NULL, NULL);
                    if (data_fd < 0)
                    {
                        snprintf(status, sizeof(status), "ERR: accept canal date");
                    }
                    else if (arg1[0] == '\0')
                    {
                        snprintf(status, sizeof(status), "ERR: lipseste numele fisierului");
                        close(data_fd);
                    }
                    else
                    {
                        int in_fd = open(arg1, O_RDONLY);
                        if (in_fd < 0)
                        {
                            snprintf(status, sizeof(status), "ERR: nu pot deschide '%s'", arg1);
                        }
                        else
                        {
                            char buf[4096];
                            ssize_t n;
                            size_t total = 0;
                            while ((n = read(in_fd, buf, sizeof(buf))) > 0)
                            {
                                ssize_t off = 0;
                                while (off < n)
                                {
                                    ssize_t w = write(data_fd, buf + off, (size_t)(n - off));
                                    if (w <= 0) break;
                                    off += w;
                                }
                                total += (size_t)n;
                            }
                            close(in_fd);
                            snprintf(status, sizeof(status), "OK: trimis '%s' (%zu octeti)", arg1, total);
                        }
                        close(data_fd);
                    }
                }
                else if (strcmp(cmd, "PUT") == 0)
                {
                    int data_fd = accept(data_listen, NULL, NULL);
                    if (data_fd < 0)
                    {
                        snprintf(status, sizeof(status), "ERR: accept canal date");
                    }
                    else if (arg2[0] == '\0')
                    {
                        snprintf(status, sizeof(status), "ERR: lipseste numele fisierului destinatie");
                        close(data_fd);
                    }
                    else
                    {
                        int out_fd = open(arg2, O_WRONLY | O_CREAT | O_TRUNC, 0666);
                        if (out_fd < 0)
                        {
                            snprintf(status, sizeof(status), "ERR: nu pot crea '%s'", arg2);
                        }
                        else
                        {
                            char buf[4096];
                            ssize_t n;
                            size_t total = 0;
                            while ((n = read(data_fd, buf, sizeof(buf))) > 0)
                            {
                                ssize_t off = 0;
                                while (off < n)
                                {
                                    ssize_t w = write(out_fd, buf + off, (size_t)(n - off));
                                    if (w <= 0) break;
                                    off += w;
                                }
                                total += (size_t)n;
                            }
                            close(out_fd);
                            snprintf(status, sizeof(status), "OK: primit '%s' (%zu octeti)", arg2, total);
                        }
                        close(data_fd);
                    }
                }

                char resp[300];
                snprintf(resp, sizeof(resp), "%s\n", status);
                if (write(cmd_fd, resp, strlen(resp)) <= 0)
                {
                    break;
                }
            }

        done_client:
            close(cmd_fd);
            close(data_listen);
            _exit(0);
        }

        close(cmd_fd);
    }

    close(cmd_listen);
    close(data_listen);


    return 0;
}
