/*
 * Problema 2 - server
 * Serverul de fisiere cu socluri; un proces fiu pentru fiecare client.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>

int main(void)
{
        uint16_t port = 5002;

    /* Evita procesele zombie fara a bloca accept() */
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

    while (1)
    {
        struct sockaddr_in cli_addr;
        socklen_t cli_len = sizeof(cli_addr);
        int conn_fd = accept(listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
        if (conn_fd < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            perror("Eroare la accept");
            break;
        }

        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Eroare la fork");
            close(conn_fd);
            continue;
        }

        if (pid == 0)
        {
            /* Procesul fiu: deserveste clientul */
            close(listen_fd);

            int fd = -1;
            char current_file[256] = "";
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
                    ssize_t n = read(conn_fd, recv_buf + used, sizeof(recv_buf) - 1 - used);
                    if (n <= 0)
                    {
                        goto cleanup_child;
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

                char resp[1024];
                resp[0] = '\0';

                if (strcmp(line, "exit") == 0)
                {
                    break;
                }
                else if (strncmp(line, "OPEN ", 5) == 0)
                {
                    char fname[256] = {0};
                    char mode[16] = "rw";
                    int parsed = sscanf(line + 5, "%255s %15s", fname, mode);

                    if (parsed < 1)
                    {
                        snprintf(resp, sizeof(resp), "ERR: sintaxa OPEN <fisier> [r|w|rw|a]");
                    }
                    else
                    {
                        if (fd >= 0)
                        {
                            close(fd);
                            fd = -1;
                        }

                        int flags = O_RDWR | O_CREAT;
                        if (strcmp(mode, "r") == 0) flags = O_RDONLY;
                        else if (strcmp(mode, "w") == 0) flags = O_WRONLY | O_CREAT | O_TRUNC;
                        else if (strcmp(mode, "a") == 0) flags = O_WRONLY | O_CREAT | O_APPEND;

                        fd = open(fname, flags, 0666);
                        if (fd < 0)
                        {
                            snprintf(resp, sizeof(resp), "ERR: nu pot deschide '%s': %s", fname, strerror(errno));
                        }
                        else
                        {
                            snprintf(current_file, sizeof(current_file), "%s", fname);
                            snprintf(resp, sizeof(resp), "OK: fisierul '%s' este deschis", current_file);
                        }
                    }
                }
                else if (strcmp(line, "CLOSE") == 0)
                {
                    if (fd < 0)
                    {
                        snprintf(resp, sizeof(resp), "ERR: niciun fisier deschis");
                    }
                    else
                    {
                        close(fd);
                        fd = -1;
                        snprintf(resp, sizeof(resp), "OK: fisierul '%s' a fost inchis", current_file);
                        current_file[0] = '\0';
                    }
                }
                else if (strncmp(line, "WRITE ", 6) == 0)
                {
                    if (fd < 0)
                    {
                        snprintf(resp, sizeof(resp), "ERR: niciun fisier deschis");
                    }
                    else
                    {
                        const char *data = line + 6;
                        size_t len = strlen(data);
                        ssize_t written = write(fd, data, len);
                        if (written < 0)
                        {
                            snprintf(resp, sizeof(resp), "ERR: scriere esuata: %s", strerror(errno));
                        }
                        else
                        {
                            snprintf(resp, sizeof(resp), "OK: scrise %zd octeti", written);
                        }
                    }
                }
                else if (strncmp(line, "READ ", 5) == 0)
                {
                    if (fd < 0)
                    {
                        snprintf(resp, sizeof(resp), "ERR: niciun fisier deschis");
                    }
                    else
                    {
                        int nbytes = atoi(line + 5);
                        if (nbytes <= 0)
                        {
                            snprintf(resp, sizeof(resp), "ERR: numar invalid de octeti");
                        }
                        else
                        {
                            if ((size_t)nbytes >= sizeof(resp) - 32)
                            {
                                nbytes = (int)(sizeof(resp) - 33);
                            }
                            char buf[960];
                            ssize_t nread = read(fd, buf, (size_t)nbytes);
                            if (nread < 0)
                            {
                                snprintf(resp, sizeof(resp), "ERR: citire esuata: %s", strerror(errno));
                            }
                            else
                            {
                                buf[nread] = '\0';
                                snprintf(resp, sizeof(resp), "OK (%zd octeti): %s", nread, buf);
                            }
                        }
                    }
                }
                else if (strncmp(line, "SEEK ", 5) == 0)
                {
                    if (fd < 0)
                    {
                        snprintf(resp, sizeof(resp), "ERR: niciun fisier deschis");
                    }
                    else
                    {
                        off_t offset = 0;
                        char whence_str[16] = "SET";
                        long tmp_off = 0;
                        if (sscanf(line + 5, "%ld %15s", &tmp_off, whence_str) < 1)
                        {
                            snprintf(resp, sizeof(resp), "ERR: sintaxa SEEK <offset> [SET|CUR|END]");
                        }
                        else
                        {
                            offset = (off_t)tmp_off;
                            int whence = SEEK_SET;
                            if (strcmp(whence_str, "CUR") == 0) whence = SEEK_CUR;
                            else if (strcmp(whence_str, "END") == 0) whence = SEEK_END;

                            off_t pos = lseek(fd, offset, whence);
                            if (pos == (off_t)-1)
                            {
                                snprintf(resp, sizeof(resp), "ERR: pozitionare esuata: %s", strerror(errno));
                            }
                            else
                            {
                                snprintf(resp, sizeof(resp), "OK: pozitie curenta %ld", (long)pos);
                            }
                        }
                    }
                }
                else if (strcmp(line, "TELL") == 0)
                {
                    if (fd < 0)
                    {
                        snprintf(resp, sizeof(resp), "ERR: niciun fisier deschis");
                    }
                    else
                    {
                        off_t pos = lseek(fd, 0, SEEK_CUR);
                        if (pos == (off_t)-1)
                        {
                            snprintf(resp, sizeof(resp), "ERR: TELL esuat: %s", strerror(errno));
                        }
                        else
                        {
                            snprintf(resp, sizeof(resp), "OK: pozitia este %ld", (long)pos);
                        }
                    }
                }
                else
                {
                    snprintf(resp, sizeof(resp),
                             "ERR: comanda necunoscuta (OPEN, CLOSE, WRITE, READ, SEEK, TELL, exit)");
                }

                size_t rlen = strlen(resp);
                char out_buf[1050];
                snprintf(out_buf, sizeof(out_buf), "%s\n", resp);
                if (write(conn_fd, out_buf, strlen(out_buf)) <= 0)
                {
                    break;
                }
                (void)rlen;
            }

        cleanup_child:
            if (fd >= 0)
            {
                close(fd);
            }
            close(conn_fd);
            _exit(0);
        }

        /* Procesul parinte inchide copia soclului client */
        close(conn_fd);
    }

    close(listen_fd);


    return 0;
}
