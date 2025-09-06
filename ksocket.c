/*=====================================
Assignment 4 Submission
Name: Akshat Pandey
Roll number: 22CS10005
ksocket.c
=====================================*/
#include "ksocket.h"

int mutex, mutex1, mutex2, shmid;
struct sembuf pop, vop;
KTP_socket_entry *SM;
int global_error;
int min(int a, int b)
{
    return a < b ? a : b;
}

void initialize_semaphores()
{
    fflush(stdout);
    int key, key1, key2, key3;
    key = ftok("/", 'a');
    key1 = ftok("/", 'b');
    key2 = ftok("/", 'c');
    key3 = ftok("/", 'd');
    if (key < 0 || key1 < 0 || key2 < 0 || key3 < 0)
    {
        perror("Error in ftok\n");
        deinitialize_semaphores();
        exit(1);
    }
    mutex = semget(key, 1, 0777);
    mutex1 = semget(key1, 1, 0777);
    mutex2 = semget(key2, 1, 0777);
    if (mutex < 0 || mutex1 < 0 || mutex2 < 0)
    {
        perror("Error in semget\n");
        deinitialize_semaphores();
        exit(1);
    }
    pop.sem_num = 0;
    pop.sem_op = -1;
    pop.sem_flg = 0;
    vop.sem_num = 0;
    vop.sem_op = 1;
    vop.sem_flg = 0;
    shmid = shmget(key3, sizeof(KTP_socket_entry) * MAX_SOCKS, 0777);
    if (shmid < 0)
    {
        perror("Error in shmget\n");
        deinitialize_semaphores();
        exit(1);
    }
    SM = (KTP_socket_entry *)shmat(shmid, NULL, 0);
    if (SM == NULL)
    {
        perror("Error in shmat\n");
        deinitialize_semaphores();
        exit(1);
    }
}

void deinitialize_semaphores()
{
    shmdt(SM);
}

int k_socket(int domain, int type, int protocol)
{
    initialize_semaphores();
    fflush(stdout);
    if (type != SOCK_KTP)
    {
        deinitialize_semaphores();
        return -1;
    }

    P(mutex);
    int avl = -1;
    for (int i = 0; i < MAX_SOCKS; i++)
    {
        if (SM[i].is_free == FREE)
        {
            avl = i;
            break;
        }
    }
    if (avl == -1)
    {
        global_error = ENOSPACE;
        V(mutex);
        deinitialize_semaphores();
        return -1;
    }
    SM[avl].is_free = TO_CREATE;
    V(mutex1);
    P(mutex2);
    SM[avl].pid = getpid();
    SM[avl].send_buf_size = 10;
    SM[avl].recv_buf_size = 10;
    SM[avl].send_window.size = 10;
    SM[avl].recv_window.size = 10;
    SM[avl].send_window.start_seq_no = 1;
    SM[avl].recv_window.start_seq_no = 1;
    for (int i = 0; i < MAX_SEQUENCE; i++)
    {
        SM[avl].send_window.seq_nos[i] = -1;
        SM[avl].last_sent_time[i] = -1;
        if (i > 0 && i < 11)
        {
            SM[avl].recv_window.seq_nos[i] = i - 1;
        }
        else
        {
            SM[avl].recv_window.seq_nos[i] = -1;
        }
    }
    for (int i = 0; i < 10; i++)
    {
        SM[avl].receive_buffer_index[i] = 0;
    }
    SM[avl].receive_buffer_pointer = 0;
    SM[avl].seq_no = 0;
    SM[avl].ack_no = 0;
    SM[avl].no_space = 0;
    V(mutex);
    deinitialize_semaphores();
    return avl;
}

int k_bind(int sockfd, struct sockaddr_in *src_addr_1, struct sockaddr_in *dest_addr_1)
{
    initialize_semaphores();
    int avl = -1;
    P(mutex);
    avl = sockfd;
    SM[avl].src_addr.sin_family = AF_INET;
    SM[avl].src_addr.sin_port = src_addr_1->sin_port;
    SM[avl].src_addr.sin_addr.s_addr = (src_addr_1->sin_addr.s_addr);
    SM[avl].is_free = TO_BIND;
    V(mutex1);
    P(mutex2);
    SM[avl].dest_addr.sin_family = AF_INET;
    SM[avl].dest_addr.sin_port = dest_addr_1->sin_port;
    SM[avl].dest_addr.sin_addr.s_addr = (dest_addr_1->sin_addr.s_addr);
    // printf("%d %d %d %d\n",SM[avl].dest_addr.sin_addr.s_addr,dest_addr_1->sin_addr.s_addr,ntohs(SM[avl].dest_addr.sin_port),ntohs(dest_addr_1->sin_port));
    V(mutex);
    deinitialize_semaphores();
    return avl;
}

ssize_t k_sendto(int sockfd, void *buf, size_t len, int flags, struct sockaddr *dest_addr, socklen_t addrlen)
{
    initialize_semaphores();
    P(mutex);
    if ((SM[sockfd].dest_addr.sin_addr.s_addr != ((struct sockaddr_in *)dest_addr)->sin_addr.s_addr) || (SM[sockfd].dest_addr.sin_port != (((struct sockaddr_in *)dest_addr)->sin_port)))
    {
        global_error = ENOTBOUND;
        printf("Not bound\n");
        V(mutex);
        deinitialize_semaphores();
        return -1;
    }
    if (SM[sockfd].send_buf_size == 0)
    { // If the buffer is full
        global_error = ENOSPACE;
        V(mutex);
        deinitialize_semaphores();
        return -1;
    }
    SM[sockfd].msg_count++;

    // Find the next sequence number to be sent
    int seq_no = SM[sockfd].send_window.start_seq_no;
    while (SM[sockfd].send_window.seq_nos[seq_no] != -1)
    {
        seq_no = (seq_no + 1) % MAX_SEQUENCE;
    }

    // Find the next buffer index to be used
    int buffer_index = -1;
    for (int i = 0; i < WINDOW_SIZE; i++)
    {
        int flag = 0;
        for (int j = 0; j < MAX_SEQUENCE; j++)
        {
            if (SM[sockfd].send_window.seq_nos[j] == i)
            {
                flag = 1;
                break;
            }
        }
        if (flag == 0)
        {
            buffer_index = i;
            break;
        }
    }

    SM[sockfd].send_buf_size--;
    SM[sockfd].send_window.seq_nos[seq_no] = buffer_index;
    for (int i = 0; i < min(len, MSG_SIZE); i++)
    {
        SM[sockfd].send_buf[buffer_index][i] = ((char *)buf)[i];
    }
    SM[sockfd].message_len[buffer_index] = len;
    SM[sockfd].last_sent_time[seq_no] = -1;
    V(mutex);
    deinitialize_semaphores();
    return len;
}

ssize_t k_recvfrom(int sockfd, void *buf, size_t len, int flags, struct sockaddr *src_addr, socklen_t *addrlen)
{
    initialize_semaphores();
    P(mutex);
    if (sockfd<0 || sockfd>MAX_SOCKS || SM[sockfd].is_free==FREE)
    {
        V(mutex);
        deinitialize_semaphores();  
        return -1;
    }
    if (SM[sockfd].receive_buffer_index[SM[sockfd].receive_buffer_pointer]) // if the pointed buffer is empty or not
    {
        // printf("Message received\n");
        // fflush(stdout);
        SM[sockfd].receive_buffer_index[SM[sockfd].receive_buffer_pointer] = 0;
        SM[sockfd].recv_window.size++;
        int seq_no = -1;
        for (int i = 0; i < MAX_SEQUENCE; i++)
        {
            if (SM[sockfd].recv_window.seq_nos[i] == SM[sockfd].receive_buffer_pointer)
            {
                seq_no = i;
                break;
            }
        }
        SM[sockfd].recv_window.seq_nos[seq_no] = -1;
        SM[sockfd].recv_window.seq_nos[(seq_no + WINDOW_SIZE) % MAX_SEQUENCE] = SM[sockfd].receive_buffer_pointer;
        int len_of_msg = SM[sockfd].message_len[SM[sockfd].receive_buffer_pointer];
        for (int i = 0; i < min(len, len_of_msg); i++)
        {
            ((char *)buf)[i] = SM[sockfd].recv_buf[SM[sockfd].receive_buffer_pointer][i];
            // printf("%c", ((char *)buf)[i]);
        }
        SM[sockfd].receive_buffer_pointer = (SM[sockfd].receive_buffer_pointer + 1) % WINDOW_SIZE;

        V(mutex);
        deinitialize_semaphores();
        return min(len, len_of_msg);
    }
    global_error = ENOMESSAGE;
    // printf("No message\n");
    V(mutex);
    deinitialize_semaphores();
    return 0;
}

int k_close(int fd)
{
    initialize_semaphores();
    P(mutex);
    SM[fd].is_free = CLOSED;
    V(mutex1);
    P(mutex2);
    V(mutex);
    deinitialize_semaphores();
    return 0;
}

Packet make_packet(int seq_no, char data[], int is_ack, int ack_no)
{
    Packet p;
    p.seq_num = seq_no;
    p.is_ack = is_ack;
    for (int i = 0; i < min(strlen(data), MSG_SIZE); i++)
    {
        p.data[i] = data[i];
    }
    p.ack_num = ack_no;
    p.data_size = strlen(data);
    return p;
}
