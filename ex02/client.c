/*
 * Problema 2 - client
 * Clientul serverului de fisiere.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

int main(void)
{
        const char *server_ip = "127.0.0.1";
    uint16_t port = 5002;

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("Eroare la socket");
        return 1;
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);

    if (inet_pton(AF_INET, server_ip, &serv_addr.sin_addr) <= 0)
    {
        perror("Eroare la inet_pton");
        close(sockfd);
        return 1;
    }

    if (connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        perror("Eroare la connect");
        close(sockfd);
        return 1;
    }

    char linie[512];
    while (1)
    {
        printf("\nComenzi: OPEN <fisier> [mod] | WRITE <text> | READ <n> | SEEK <off> [SET|CUR|END] | TELL | CLOSE | exit\n");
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

        char send_buf[540];
        snprintf(send_buf, sizeof(send_buf), "%s\n", linie);
        if (write(sockfd, send_buf, strlen(send_buf)) <= 0)
        {
            perror("Eroare la write");
            break;
        }

        if (strcmp(linie, "exit") == 0)
        {
            break;
        }

        char resp_buf[1024];
        size_t total = 0;
        while (total < sizeof(resp_buf) - 1)
        {
            ssize_t n = read(sockfd, resp_buf + total, sizeof(resp_buf) - 1 - total);
            if (n <= 0)
            {
                break;
            }
            total += (size_t)n;
            resp_buf[total] = '\0';
            if (strchr(resp_buf, '\n') != NULL)
            {
                break;
            }
        }

        if (total == 0)
        {
            printf("Conexiunea a fost inchisa de server.\n");
            break;
        }

        resp_buf[strcspn(resp_buf, "\r\n")] = '\0';
        printf("Server: %s\n", resp_buf);
    }

    close(sockfd);


    return 0;
}
