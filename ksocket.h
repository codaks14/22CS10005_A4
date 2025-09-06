/*=====================================
Assignment 4 Submission
Name: Akshat Pandey
Roll number: 22CS10005
ksocket.h
=====================================*/
#ifndef KSOCKET_H
#define KSOCKET_H

#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include<unistd.h>
#include<sys/types.h>
#include<signal.h>
#include<errno.h>
#include<sys/time.h>
#include<sys/select.h>
#include<sys/socket.h>
#include<arpa/inet.h>
#include<sys/wait.h>
#include<sys/sem.h>
#include<sys/shm.h>
#include<time.h>
#include<pthread.h>

#define PROB 0.05
#define T 5000000
#define MSG_SIZE 512
#define WINDOW_SIZE 10
#define MAX_SOCKS 100
#define SOCK_KTP 3
#define MAX_SEQUENCE 256
#define FREE 101
#define TO_CREATE 102
#define TO_BIND 103
#define READY 104
#define CLOSED 105
#define ENOSPACE 106
#define ENOTBOUND 107
#define ENOMESSAGE 108  
#define P(s) semop(s,&pop,1)
#define V(s) semop(s,&vop,1)

typedef struct {
    // ith index denotes the ith packet in the window
    int seq_nos[MAX_SEQUENCE];
    int size;
    int start_seq_no;
} Wnd;

typedef struct {
    int is_free;
    pid_t pid;
    int udp_sock_id;
    struct sockaddr_in src_addr;
    struct sockaddr_in dest_addr;

    char send_buf[WINDOW_SIZE][MSG_SIZE];
    int send_buf_size;

    char recv_buf[WINDOW_SIZE][MSG_SIZE];
    int recv_buf_size;
    int receive_buffer_pointer;
    int receive_buffer_index[WINDOW_SIZE];
    int no_space;

    Wnd send_window;
    Wnd recv_window;
    int message_len[WINDOW_SIZE];
    time_t last_sent_time[MAX_SEQUENCE];
    int seq_no;
    int ack_no;
    int transmission_count;
    int msg_count;
} KTP_socket_entry;

typedef struct {
    int seq_num;
    int is_ack;
    char data[MSG_SIZE];
    int ack_num;
    int data_size;
} Packet;


int k_socket(int domain,int type,int protocol);
int k_bind(int sockfd,struct sockaddr_in *src_addr_1,struct sockaddr_in *dest_addr_1);
ssize_t k_sendto(int sockfd, void *buf, size_t len, int flags,struct sockaddr *dest_addr, socklen_t addrlen);
ssize_t k_recvfrom(int sockfd, void *buf, size_t len, int flags,struct sockaddr *src_addr, socklen_t *addrlen);
int k_close(int fd);
void initialize_semaphores();
void deinitialize_semaphores();

#endif // KSOCKET_H
