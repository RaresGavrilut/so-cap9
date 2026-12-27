/*
 * Problema 1 - server
 * Serverul de la Capitolul 8, Problema 1, cu socluri.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>

int main(void)
{
       uint16_t port = 5001;
    enum { MAX_CLIENTS = FD_SETSIZE };

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0)
    {
        perror("Eroare la socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("Eroare la bind");
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, 16) < 0)
    {
        perror("Eroare la listen");
        close(listen_fd);
        return 1;
    }

    FILE *out = fopen("mesaje_socket.txt", "a");
    if (!out)
    {
        perror("Eroare la deschiderea fisierului");
        close(listen_fd);
        return 1;
    }

    int client_fd[MAX_CLIENTS];
    int client_cnt[MAX_CLIENTS];
    char client_buf[MAX_CLIENTS][1024];
    size_t client_used[MAX_CLIENTS];

    for (int i = 0; i < MAX_CLIENTS; i++)
    {
        client_fd[i] = -1;
        client_cnt[i] = 0;
        client_buf[i][0] = '\0';
        client_used[i] = 0;
    }

    int nr_tot = 0;

    while (1)
    {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(listen_fd, &readfds);
        int max_fd = listen_fd;

        for (int i = 0; i < MAX_CLIENTS; i++)
        {
            if (client_fd[i] >= 0)
            {
                FD_SET(client_fd[i], &readfds);
                if (client_fd[i] > max_fd)
                {
                    max_fd = client_fd[i];
                }
            }
        }

        int ready = select(max_fd + 1, &readfds, NULL, NULL, NULL);
        if (ready < 0)
        {
            perror("Eroare la select");
            break;
        }

        if (FD_ISSET(listen_fd, &readfds))
        {
            struct sockaddr_in cli_addr;
            socklen_t cli_len = sizeof(cli_addr);
            int conn_fd = accept(listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
            if (conn_fd >= 0)
            {
                int slot = -1;
                for (int i = 0; i < MAX_CLIENTS; i++)
                {
                    if (client_fd[i] < 0)
                    {
                        slot = i;
                        break;
                    }
                }
                if (slot >= 0)
                {
                    client_fd[slot] = conn_fd;
                    client_cnt[slot] = 0;
                    client_used[slot] = 0;
                    client_buf[slot][0] = '\0';
                }
                else
                {
                    close(conn_fd);
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++)
        {
            int fd = client_fd[i];
            if (fd < 0 || !FD_ISSET(fd, &readfds))
            {
                continue;
            }

            size_t cap = sizeof(client_buf[i]) - 1 - client_used[i];
            ssize_t n = (cap > 0) ? read(fd, client_buf[i] + client_used[i], cap) : 0;
            if (n <= 0)
            {
                close(fd);
                client_fd[i] = -1;
                client_used[i] = 0;
                continue;
            }

            client_used[i] += (size_t)n;
            client_buf[i][client_used[i]] = '\0';

            char *nl;
            int closed_here = 0;
            while ((nl = strchr(client_buf[i], '\n')) != NULL)
            {
                *nl = '\0';
                client_buf[i][strcspn(client_buf[i], "\r")] = '\0';

                if (client_buf[i][0] == '\0')
                {
                    close(fd);
                    client_fd[i] = -1;
                    client_used[i] = 0;
                    closed_here = 1;
                    break;
                }

                nr_tot++;
                client_cnt[i]++;

                fprintf(out, "fd=%d:%s\n", fd, client_buf[i]);
                fflush(out);

                char resp[64];
                snprintf(resp, sizeof(resp), "%d:%d\n", nr_tot, client_cnt[i]);
                write(fd, resp, strlen(resp));

                size_t rest = client_used[i] - (size_t)((nl + 1) - client_buf[i]);
                memmove(client_buf[i], nl + 1, rest + 1);
                client_used[i] = rest;
            }

            if (closed_here)
            {
                continue;
            }
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++)
    {
        if (client_fd[i] >= 0)
        {
            close(client_fd[i]);
        }
    }
    fclose(out);
    close(listen_fd);


    return 0;
}
