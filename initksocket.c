/*=====================================
Assignment 4 Submission
Name: Akshat Pandey
Roll number: 22CS10005
initksocket.c
=====================================*/
#include "ksocket.h"

int max(int a, int b)
{
    return a > b ? a : b;
}
int drop_message(float p)
{
    float r = (float)rand() / (float)RAND_MAX;
    if (r < p)
    {
        return 1;
    }
    return 0;
}
int mutex, mutex1, mutex2, shmid;
struct sembuf pop, vop;
int key, key1, key2, key3;
KTP_socket_entry *SM;

void help()
{
    key = ftok("/", 'a');
    key1 = ftok("/", 'b');
    key2 = ftok("/", 'c');
    key3 = ftok("/", 'd');

    mutex = semget(key, 1, 0777);   // for shared memory
    mutex1 = semget(key1, 1, 0777); // for creating and accessing sockets
    mutex2 = semget(key2, 1, 0777); // for creating and accessing sockets
    shmid = shmget(key3, sizeof(KTP_socket_entry) * MAX_SOCKS, 0777);

    semctl(mutex, 0, IPC_RMID);
    semctl(mutex1, 0, IPC_RMID);
    semctl(mutex2, 0, IPC_RMID);
    shmctl(shmid, IPC_RMID, 0);
}
void signal_handler(int signal)
{
    printf("Cleaned up\n");
    if (signal == SIGINT)
    {
        shmdt(SM);
        semctl(mutex, 0, IPC_RMID);
        semctl(mutex1, 0, IPC_RMID);
        semctl(mutex2, 0, IPC_RMID);
        shmctl(shmid, IPC_RMID, 0);
        exit(0);
    }
}

void *S()
{
    while (1)
    {
        usleep(T / 2);
        P(mutex);
        for (int i = 0; i < MAX_SOCKS; i++)
        {
            if (SM[i].is_free == READY)
            {
                int j = SM[i].send_window.start_seq_no;
                int flag = 0;
                struct sockaddr_in client_addr;
                client_addr.sin_family = AF_INET;
                client_addr.sin_port = (SM[i].dest_addr.sin_port);
                client_addr.sin_addr.s_addr = (SM[i].dest_addr.sin_addr.s_addr);
                while (j != (SM[i].send_window.start_seq_no + SM[i].send_window.size) % MAX_SEQUENCE)
                {
                    if (SM[i].last_sent_time[j] != -1 && ((int)time(NULL) - SM[i].last_sent_time[j]) > (T / 1000000))
                    {
                        flag = 1;
                        break;
                    }
                    j = (j + 1) % MAX_SEQUENCE;
                }

                if (flag)
                {
                    // Sending all packets in the window for which ACK has not been received
                    j = SM[i].send_window.start_seq_no;
                    for (int k = 0; k < i; k++)
                        printf("\t");
                    printf("Socket %d : Timeout....Sending all the packets in the window for which ACK has not been received\n", i);
                    for (int k = 0; k < i; k++)
                        printf("\t");
                    printf("Socket %d : Send window size : %d, Start sequence number : %d\n", i, SM[i].send_window.size, SM[i].send_window.start_seq_no);
                    fflush(stdout);
                    while (j != (SM[i].send_window.start_seq_no + SM[i].send_window.size) % MAX_SEQUENCE)
                    {
                        if (SM[i].send_window.seq_nos[j] != -1)
                        {
                            Packet send_packet;
                            send_packet.seq_num = j;
                            send_packet.is_ack = 0;
                            for (int k = 0; k < SM[i].message_len[SM[i].send_window.seq_nos[j]]; k++)
                            {
                                send_packet.data[k] = SM[i].send_buf[SM[i].send_window.seq_nos[j]][k];
                            }
                            send_packet.data_size = SM[i].message_len[SM[i].send_window.seq_nos[j]];
                            if (sendto(SM[i].udp_sock_id, &send_packet, sizeof(send_packet), 0, (struct sockaddr *)&client_addr, sizeof(client_addr)) < 0)
                            {
                                perror("sendto");
                                signal_handler(SIGINT);
                            }
                            for (int k = 0; k < i; k++)
                                printf("\t");
                            printf("Socket %d : Sending packet with sequence number %d\n", i, j);
                            SM[i].transmission_count++;
                            SM[i].last_sent_time[j] = (int)time(NULL);
                        }
                        j = (j + 1) % MAX_SEQUENCE;
                    }
                }
                else
                {
                    j = SM[i].send_window.start_seq_no;
                    while (j != (SM[i].send_window.start_seq_no + SM[i].send_window.size) % MAX_SEQUENCE)
                    {
                        if (SM[i].send_window.seq_nos[j] != -1 && SM[i].last_sent_time[j] == -1)
                        {
                            Packet send_packet;
                            send_packet.seq_num = j;
                            send_packet.is_ack = 0;
                            for (int k = 0; k < SM[i].message_len[SM[i].send_window.seq_nos[j]]; k++)
                            {
                                send_packet.data[k] = SM[i].send_buf[SM[i].send_window.seq_nos[j]][k];
                            }
                            send_packet.data_size = SM[i].message_len[SM[i].send_window.seq_nos[j]];
                            if (sendto(SM[i].udp_sock_id, &send_packet, sizeof(send_packet), 0, (struct sockaddr *)&client_addr, sizeof(client_addr)) < 0)
                            {
                                perror("sendto");
                                signal_handler(SIGINT);
                            }
                            for (int k = 0; k < i; k++)
                                printf("\t");
                            printf("Socket %d : Sending packet with sequence number %d for the first time\n", i, j);
                            SM[i].transmission_count++;
                            SM[i].last_sent_time[j] = (int)time(NULL);
                        }
                        j = (j + 1) % MAX_SEQUENCE;
                    }
                }
            }
        }
        V(mutex);
    }
    return NULL;
}

void *R()
{
    fd_set current_sockets;
    struct timeval timeout;
    FD_ZERO(&current_sockets);
    int max_fd = 0;
    while (1)
    {
        timeout.tv_sec = T / 1000000;
        timeout.tv_usec = T % 1000000;
        fd_set ready_sockets = current_sockets;
        int n;

        n = select(max_fd + 1, &ready_sockets, NULL, NULL, &timeout);
        if (n == -1)
        {
            // perror("select()");
            // exit(1);
        }
        if (n <= 0)
        { // This is for Timeout
            FD_ZERO(&current_sockets);
            max_fd = 0;
            P(mutex);
            for (int i = 0; i < MAX_SOCKS; i++)
            {
                if (SM[i].is_free == READY)
                {
                    FD_SET(SM[i].udp_sock_id, &current_sockets);
                    max_fd = max(max_fd, SM[i].udp_sock_id);

                    if (SM[i].no_space && SM[i].recv_window.size > 0)
                    {
                        SM[i].no_space = 0;
                    }

                    int last_seq_no = (SM[i].recv_window.start_seq_no + MAX_SEQUENCE - 1) % MAX_SEQUENCE;
                    struct sockaddr_in client_addr;
                    client_addr.sin_family = AF_INET;
                    client_addr.sin_port = (SM[i].dest_addr.sin_port);
                    client_addr.sin_addr.s_addr = (SM[i].dest_addr.sin_addr.s_addr);

                    Packet ack_packet;
                    ack_packet.seq_num = last_seq_no;
                    ack_packet.is_ack = 1;
                    ack_packet.data_size = SM[i].recv_window.size;
                    sendto(SM[i].udp_sock_id, &ack_packet, sizeof(ack_packet), 0, (struct sockaddr *)&client_addr, sizeof(client_addr));
                    // printf("Socket %d : Sent ACK for sequence number %d\n",i,last_seq_no);
                }
            }
            V(mutex);
        }
        else
        {
            P(mutex);
            for (int i = 0; i < MAX_SOCKS; i++)
            {
                if (FD_ISSET(SM[i].udp_sock_id, &ready_sockets) && SM[i].is_free == READY)
                {
                    // This socket is available to read
                    Packet received_packet;
                    struct sockaddr_in client_addr;
                    client_addr.sin_family = AF_INET;
                    client_addr.sin_port = (SM[i].dest_addr.sin_port);
                    client_addr.sin_addr.s_addr = (SM[i].dest_addr.sin_addr.s_addr);
                    if (recvfrom(SM[i].udp_sock_id, &received_packet, sizeof(received_packet), 0, NULL, NULL) < 0)
                    {
                        perror("recvfrom");
                        signal_handler(SIGINT);
                    }
                    if (drop_message(PROB))
                    {
                        if (i != 0)
                        {
                            for (int k = 0; k < i; k++)
                                printf("\t");
                            printf("Socket %d : Dropped packet with sequence number %d\n", i, received_packet.seq_num);
                        }
                        else
                        {
                            printf("Socket %d : Dropped ACK packet with sequence number %d\n", i, received_packet.seq_num);
                        }
                        continue;
                    }
                    if (received_packet.is_ack)
                    {
                        // received packet is an acknowledgement
                        int seq_no = received_packet.seq_num;
                        int recv_wnd_size = received_packet.data_size;
                        if (SM[i].send_window.seq_nos[seq_no] >= 0)
                        {
                            for (int k = 0; k < i; k++)
                                printf("\t");
                            printf("Socket %d : Received ACK for sequence number %d\n", i, received_packet.seq_num);
                            int j = SM[i].send_window.start_seq_no;
                            while (j != (seq_no + 1) % MAX_SEQUENCE)
                            {
                                SM[i].send_window.seq_nos[j] = -1;
                                SM[i].last_sent_time[j] = -1;
                                SM[i].send_buf_size++;
                                j = (j + 1) % MAX_SEQUENCE;
                            }
                            SM[i].send_window.start_seq_no = (seq_no + 1) % MAX_SEQUENCE;
                        }
                        SM[i].send_window.size = recv_wnd_size;
                    }
                    else
                    {
                        // received packet is a data packet
                        for (int k = 0; k < i; k++)
                            printf("\t");
                        printf("Socket %d : Received data packet with sequence number %d\n", i, received_packet.seq_num);
                        fflush(stdout);
                        int seq_no = received_packet.seq_num;
                        int msg_len = received_packet.data_size;
                        if (seq_no == SM[i].recv_window.start_seq_no)
                        { // the message is in order
                            int buffer_index = SM[i].recv_window.seq_nos[seq_no];
                            // printf("Socket %d : Buffer index : %d\n",i,buffer_index);
                            // fflush(stdout);
                            for (int j = 0; j < msg_len; j++)
                            {
                                SM[i].recv_buf[buffer_index][j] = received_packet.data[j];
                            }
                            SM[i].receive_buffer_index[buffer_index] = 1;
                            // SM[i].recv_window.size--;
                            SM[i].message_len[buffer_index] = msg_len;

                            while (SM[i].recv_window.seq_nos[SM[i].recv_window.start_seq_no] >= 0 && SM[i].receive_buffer_index[SM[i].recv_window.seq_nos[SM[i].recv_window.start_seq_no]] == 1)
                            {
                                SM[i].recv_window.start_seq_no = (SM[i].recv_window.start_seq_no + 1) % MAX_SEQUENCE;
                                SM[i].recv_window.size--;
                            }
                        }
                        else
                        {
                            // the message is out of order
                            if (SM[i].recv_window.seq_nos[seq_no] >= 0 && SM[i].receive_buffer_index[SM[i].recv_window.seq_nos[seq_no]] == 0)
                            {
                                int buffer_index = SM[i].recv_window.seq_nos[seq_no];
                                // printf("Socket %d : Buffer index : %d\n",i,buffer_index);
                                // fflush(stdout);
                                for (int j = 0; j < msg_len; j++)
                                {
                                    SM[i].recv_buf[buffer_index][j] = received_packet.data[j];
                                }
                                SM[i].receive_buffer_index[buffer_index] = 1;
                                // SM[i].recv_window.size--;
                                SM[i].message_len[buffer_index] = msg_len;
                            }
                        }
                        if (SM[i].recv_window.size == 0)
                        {
                            SM[i].no_space = 1;
                        }
                        Packet ack_packet;
                        int last_seq_no = (SM[i].recv_window.start_seq_no + MAX_SEQUENCE - 1) % MAX_SEQUENCE;
                        ack_packet.seq_num = last_seq_no;
                        ack_packet.is_ack = 1;
                        ack_packet.data_size = SM[i].recv_window.size;
                        sendto(SM[i].udp_sock_id, &ack_packet, sizeof(ack_packet), 0, (struct sockaddr *)&client_addr, sizeof(client_addr));
                        for (int k = 0; k < i; k++)
                            printf("\t");
                        printf("Socket %d : Sent ACK for (data) sequence number %d\n", i, last_seq_no);
                    }
                }
            }
            V(mutex);
        }
    }
    return NULL;
}

void *G()
{
    while (1)
    {
        sleep(T / 1000000);
        P(mutex);
        for (int i = 0; i < MAX_SOCKS; i++)
        {
            if (SM[i].is_free != FREE && kill(SM[i].pid, 0) < 0 && errno == ESRCH)
            {
                if ((close(SM[i].udp_sock_id)) < 0)
                {
                    perror("Error in close\n");
                    fflush(stdout);
                    continue;
                }
                SM[i].is_free = CLOSED;
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Socket %d : CLOSED by garbage collector\n", i);
                fflush(stdout);
            }
        }
        V(mutex);
    }
    printf("Garbage collector exited\n");
    fflush(stdout);
    return NULL;
}

int main()
{
    help();
    srand(time(0));
    signal(SIGINT, signal_handler);
    key = ftok("/", 'a');
    key1 = ftok("/", 'b');
    key2 = ftok("/", 'c');
    key3 = ftok("/", 'd');
    if (key == -1 || key1 == -1 || key2 == -1 || key3 == -1)
    {
        perror("Error in ftok\n");
        exit(1);
    }
    mutex = semget(key, 1, IPC_CREAT | 0777);
    mutex1 = semget(key1, 1, IPC_CREAT | 0777);
    mutex2 = semget(key2, 1, IPC_CREAT | 0777);
    if (mutex == -1 || mutex1 == -1 || mutex2 == -1)
    {
        perror("Error in semget\n");
        exit(1);
    }
    if (semctl(mutex, 0, SETVAL, 1) < 0)
    {
        perror("Error in semctl\n");
        exit(1);
    }
    if (semctl(mutex1, 0, SETVAL, 0) < 0)
    {
        perror("Error in semctl\n");
        exit(1);
    }
    if (semctl(mutex2, 0, SETVAL, 0) < 0)
    {
        perror("Error in semctl\n");
        exit(1);
    }
    pop.sem_num = 0;
    pop.sem_op = -1;
    pop.sem_flg = 0;
    vop.sem_num = 0;
    vop.sem_op = 1;
    vop.sem_flg = 0;
    int shmid = shmget(key3, sizeof(KTP_socket_entry) * MAX_SOCKS, IPC_CREAT | 0777);
    if (shmid < 0)
    {
        perror("Error in shmget\n");
        exit(1);
    }
    SM = (KTP_socket_entry *)shmat(shmid, NULL, 0);
    if (SM == NULL)
    {
        perror("Error in shmat\n");
        exit(1);
    }
    for (int i = 0; i < MAX_SOCKS; i++)
    {
        SM[i].is_free = FREE;
    }
    // printf("HELLO2\n");
    // fflush(stdout);
    pthread_t S_thread, R_thread, G_thread;
    if (pthread_create(&S_thread, NULL, S, NULL) < 0)
    {
        perror("Error in creating thread\n");
        exit(1);
    }
    if (pthread_create(&R_thread, NULL, R, NULL) < 0)
    {
        perror("Error in creating thread\n");
        exit(1);
    }
    if (pthread_create(&G_thread, NULL, G, NULL) < 0)
    {
        perror("Error in creating thread\n");
        exit(1);
    }
    // printf("HELLO3\n");
    // fflush(stdout);
    while (1)
    {
        P(mutex1);
        for (int i = 0; i < MAX_SOCKS; i++)
        {
            if (SM[i].is_free == TO_CREATE)
            {
                SM[i].udp_sock_id = socket(AF_INET, SOCK_DGRAM, 0);
                if (SM[i].udp_sock_id < 0)
                {
                    perror("Error in socket\n");
                    signal_handler(SIGINT);
                }
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Socket %d created\n", i);
                SM[i].is_free = TO_BIND;
                break;
            }
            else if (SM[i].is_free == TO_BIND)
            {
                struct sockaddr_in server_addr;
                server_addr.sin_family = AF_INET;
                server_addr.sin_port = (SM[i].src_addr.sin_port);
                server_addr.sin_addr.s_addr = (SM[i].src_addr.sin_addr.s_addr);
                if (bind(SM[i].udp_sock_id, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
                {
                    perror("Error in bind\n");
                    // signal_handler(SIGINT);
                }
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Socket %d bound to source %s:%d\n", i, inet_ntoa(server_addr.sin_addr), ntohs(server_addr.sin_port));
                SM[i].is_free = READY;
                break;
            }
            else if (SM[i].is_free == CLOSED)
            {
                SM[i].is_free = FREE;
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Closing %d\n", i);
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Drop probability is %f\n", PROB);
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Total number of messages sent : %d\n", SM[i].msg_count);
                for (int k = 0; k < i; k++)
                    printf("\t");
                printf("Total number of transmissions : %d\n", SM[i].transmission_count);
                close(SM[i].udp_sock_id);
                break;
            }
        }
        V(mutex2);
    }
    return 0;
}