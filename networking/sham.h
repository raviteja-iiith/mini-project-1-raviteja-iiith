#ifndef SHAM_H
#define SHAM_H

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <openssl/evp.h>
#include <openssl/md5.h>

#define MAX_DATA_SIZE 1024
#define MAX_BUFFER_SIZE 8192
#define SLIDING_WINDOW_SIZE 10
#define RTO_MS 500
#define MAX_FILENAME_LEN 256

// S.H.A.M. Header Structure
struct sham_header {
    uint32_t seq_num;      // Sequence Number
    uint32_t ack_num;      // Acknowledgment Number
    uint16_t flags;        // Control flags (SYN, ACK, FIN)
    uint16_t window_size;  // Flow control window size
};

// S.H.A.M. Packet Structure
struct sham_packet {
    struct sham_header header;
    char data[MAX_DATA_SIZE];
};

// Control Flags
#define SYN_FLAG 0x1
#define ACK_FLAG 0x2
#define FIN_FLAG 0x4

// Connection States
typedef enum {
    CLOSED,
    LISTEN,
    SYN_SENT,
    SYN_RECEIVED,
    ESTABLISHED,
    FIN_WAIT_1,
    FIN_WAIT_2,
    CLOSE_WAIT,
    CLOSING,
    LAST_ACK,
    TIME_WAIT
} connection_state_t;

// Sliding Window Entry
struct window_entry {
    struct sham_packet packet;
    struct timeval send_time;
    int data_len;
    int acked;
};

// Connection Structure
struct connection {
    int sockfd;
    struct sockaddr_in addr;
    socklen_t addr_len;
    connection_state_t state;
    
    // Sequence numbers
    uint32_t send_seq;
    uint32_t recv_seq;
    uint32_t last_ack_received;
    
    // Sliding window
    struct window_entry send_window[SLIDING_WINDOW_SIZE];
    int window_start;
    int window_end;
    
    // Flow control
    uint16_t recv_window_size;
    uint16_t send_window_size;
    char recv_buffer[MAX_BUFFER_SIZE];
    int recv_buffer_size;
    
    // Packet loss simulation
    double loss_rate;
};

// Function declarations
void log_event(const char* format, ...);
void init_logging();
void close_logging();
int should_drop_packet(double loss_rate);
void send_packet(struct connection* conn, struct sham_packet* packet, int data_len);
int receive_packet(struct connection* conn, struct sham_packet* packet);
void handle_timeout(struct connection* conn);
int establish_connection_client(struct connection* conn);
int establish_connection_server(struct connection* conn);
void close_connection(struct connection* conn, int is_initiator);
void calculate_md5(const char* filename);

// Global variables
extern FILE* log_file;
extern int logging_enabled;

#endif