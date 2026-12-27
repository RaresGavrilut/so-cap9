/*
 * Problema 1 - client
 * Clientul de la Capitolul 8, Problema 1, cu socluri.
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
    uint16_t port = 5001;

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

    int nr_tot = 0;
    int nr_crt = 0;
    char linie[512];

    while (1)
    {
        printf("%d:%d:", nr_tot, nr_crt);
        fflush(stdout);

        if (!fgets(linie, sizeof(linie), stdin))
        {
            break;
        }

        linie[strcspn(linie, "\r\n")] = '\0';

        char send_buf[540];
        snprintf(send_buf, sizeof(send_buf), "%s\n", linie);
        if (write(sockfd, send_buf, strlen(send_buf)) <= 0)
        {
            perror("Eroare la write");
            break;
        }

        if (linie[0] == '\0')
        {
            break;
        }

        char recv_buf[128];
        ssize_t n = read(sockfd, recv_buf, sizeof(recv_buf) - 1);
        if (n <= 0)
        {
            break;
        }
        recv_buf[n] = '\0';

        int r_tot = 0, r_crt = 0;
        if (sscanf(recv_buf, "%d:%d", &r_tot, &r_crt) == 2)
        {
            nr_tot = r_tot;
            nr_crt = r_crt;
        }
    }

    close(sockfd);


    return 0;
}
