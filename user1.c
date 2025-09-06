/*=====================================
Assignment 4 Submission
Name: Akshat Pandey
Roll number: 22CS10005
user1.c
=====================================*/
#include <stdio.h>
#include "ksocket.h"
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

int main(int argc, char *argv[])
{
    if(argc!=4)
    {
        printf("Usage: %s <port_number> <port_number1> <filename>\n",argv[0]);
        return 0;
    }
    int sockfd;
    struct sockaddr_in servaddr, cliaddr;
    char buf[512];
    if ((sockfd = k_socket(AF_INET, SOCK_KTP, 0)) < 0)
    {
        printf("Socket creation failed\n");
        return 0;
    }

    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = inet_addr("127.0.0.1");
    int port_number=atoi(argv[1]);
    servaddr.sin_port = htons(port_number);

    cliaddr.sin_family = AF_INET;
    cliaddr.sin_addr.s_addr = inet_addr("127.0.0.1");
    int port_number1=atoi(argv[2]);
    cliaddr.sin_port = htons(port_number1);

    if ((k_bind(sockfd, (struct sockaddr_in *)&servaddr, (struct sockaddr_in *)&cliaddr)) < 0)
    {
        printf("Bind failed\n");
        return 0;
    }
    FILE *fp;
    char filename[100];
    strcpy(filename, argv[3]);
    fp = fopen(filename, "r");
    if (fp == NULL)
    {
        perror("Error in opening file\n");
        return 1;
    }
    // printf("File %s opened\n", filename);
    // sleep(5);
    char c;
    int len = 0;
    int cnt = 0;
    while ((c = fgetc(fp)) != EOF)
    {
        buf[len++] = c;
        if (len == 512)
        {
            while (k_sendto(sockfd, buf, len, 0, (struct sockaddr *)&cliaddr, sizeof(cliaddr)) < 0)
                ;
            printf("Sent message %d, size = %d\n", cnt + 1, len);
            cnt++;
            len = 0;
        }
    }
    fclose(fp);
    if (len == 0)
    {
        buf[len] = '#';
        len++;
        while (k_sendto(sockfd, buf, len, 0, (struct sockaddr *)&cliaddr, sizeof(cliaddr)) < 0)
            ;
        printf("Sent message %d, size = %d\n", cnt + 1, len);
        cnt++;
    }
    else
    {
        buf[len] = '#';
        len++;
        // printf("%d\n",len);
        while (k_sendto(sockfd, buf, len, 0, (struct sockaddr *)&cliaddr, sizeof(cliaddr)) < 0)
            ;
        printf("Sent message %d, size = %d\n", cnt + 1, len);
        cnt++;
    }

    printf("Hey all messages are sent....GOOOD BYEEEE\n");
    sleep(20);
    if (k_close(sockfd) < 0)
    {
        perror("Error in closing\n");
        return 1;
    }

    return 0;
}