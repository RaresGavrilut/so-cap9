/*
 * Problema 3 - client
 * Clientul cu doua canale: unul de comenzi si unul de date.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <fcntl.h>

int main(void)
{
        const char *server_ip = "127.0.0.1";
    uint16_t cmd_port = 5003;
    uint16_t data_port = 5004;

    int cmd_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (cmd_fd < 0)
    {
        perror("Eroare la socket (comenzi)");
        return 1;
    }

    struct sockaddr_in cmd_addr;
    memset(&cmd_addr, 0, sizeof(cmd_addr));
    cmd_addr.sin_family = AF_INET;
    cmd_addr.sin_port = htons(cmd_port);

    if (inet_pton(AF_INET, server_ip, &cmd_addr.sin_addr) <= 0)
    {
        perror("Eroare la inet_pton (comenzi)");
        close(cmd_fd);
        return 1;
    }

    if (connect(cmd_fd, (struct sockaddr *)&cmd_addr, sizeof(cmd_addr)) < 0)
    {
        perror("Eroare la connect (comenzi)");
        close(cmd_fd);
        return 1;
    }

    char linie[512];
    while (1)
    {
        printf("\nComenzi: LIST | GET <fisier_remote> <fisier_local> | PUT <fisier_local> <fisier_remote> | QUIT\n");
        printf("> ");
        fflush(stdout);

        if (!fgets(linie, sizeof(linie), stdin))
        {
            break;
        }

        linie[strcspn(linie, "\r\n")] = '\0';
        if (linie[0] == '\0')
        {
            continue;
        }

        char cmd[32] = {0};
        char arg1[256] = {0};
        char arg2[256] = {0};
        sscanf(linie, "%31s %255s %255s", cmd, arg1, arg2);

        char send_buf[540];
        snprintf(send_buf, sizeof(send_buf), "%s\n", linie);
        if (write(cmd_fd, send_buf, strlen(send_buf)) <= 0)
        {
            perror("Eroare la write pe canalul de comenzi");
            break;
        }

        if (strcmp(cmd, "QUIT") == 0 || strcmp(cmd, "quit") == 0)
        {
            break;
        }

        int data_fd = -1;
        if (strcmp(cmd, "LIST") == 0 || strcmp(cmd, "GET") == 0 || strcmp(cmd, "PUT") == 0)
        {
            data_fd = socket(AF_INET, SOCK_STREAM, 0);
            if (data_fd < 0)
            {
                perror("Eroare la socket (date)");
                break;
            }

            struct sockaddr_in data_addr;
            memset(&data_addr, 0, sizeof(data_addr));
            data_addr.sin_family = AF_INET;
            data_addr.sin_port = htons(data_port);
            inet_pton(AF_INET, server_ip, &data_addr.sin_addr);

            if (connect(data_fd, (struct sockaddr *)&data_addr, sizeof(data_addr)) < 0)
            {
                perror("Eroare la connect (date)");
                close(data_fd);
                break;
            }
        }

        if (strcmp(cmd, "LIST") == 0)
        {
            char buf[1024];
            ssize_t n;
            printf("--- Lista fisiere ---\n");
            while ((n = read(data_fd, buf, sizeof(buf) - 1)) > 0)
            {
                buf[n] = '\0';
                fputs(buf, stdout);
            }
            printf("--------------------\n");
            close(data_fd);
        }
        else if (strcmp(cmd, "GET") == 0)
        {
            if (arg1[0] == '\0' || arg2[0] == '\0')
            {
                printf("Sintaxa: GET <fisier_remote> <fisier_local>\n");
                close(data_fd);
            }
            else
            {
                int out_fd = open(arg2, O_WRONLY | O_CREAT | O_TRUNC, 0666);
                if (out_fd < 0)
                {
                    perror("Eroare la crearea fisierului local");
                    close(data_fd);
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
                            if (w <= 0)
                            {
                                break;
                            }
                            off += w;
                        }
                        total += (size_t)n;
                    }
                    close(out_fd);
                    close(data_fd);
                    printf("Descarcat '%s' -> '%s' (%zu octeti)\n", arg1, arg2, total);
                }
            }
        }
        else if (strcmp(cmd, "PUT") == 0)
        {
            if (arg1[0] == '\0' || arg2[0] == '\0')
            {
                printf("Sintaxa: PUT <fisier_local> <fisier_remote>\n");
                close(data_fd);
            }
            else
            {
                int in_fd = open(arg1, O_RDONLY);
                if (in_fd < 0)
                {
                    perror("Eroare la deschiderea fisierului local");
                    close(data_fd);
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
                            if (w <= 0)
                            {
                                break;
                            }
                            off += w;
                        }
                        total += (size_t)n;
                    }
                    close(in_fd);
                    close(data_fd);
                    printf("Incarcat '%s' -> '%s' (%zu octeti)\n", arg1, arg2, total);
                }
            }
        }

        char resp[512];
        ssize_t rn = read(cmd_fd, resp, sizeof(resp) - 1);
        if (rn <= 0)
        {
            printf("Serverul a inchis canalul de comenzi.\n");
            break;
        }
        resp[rn] = '\0';
        resp[strcspn(resp, "\r\n")] = '\0';
        printf("Control: %s\n", resp);
    }

    close(cmd_fd);


    return 0;
}
