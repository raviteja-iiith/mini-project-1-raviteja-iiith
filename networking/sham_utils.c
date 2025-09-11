#include "sham.h"
#include <stdarg.h>

FILE* log_file = NULL;
int logging_enabled = 0;

void init_logging() {
    char* env_log = getenv("RUDP_LOG");
    if (env_log && strcmp(env_log, "1") == 0) {
        logging_enabled = 1;
    }
}

void log_event(const char* format, ...) {
    if (!logging_enabled || !log_file) return;
    
    char time_buffer[30];
    struct timeval tv;
    time_t curtime;
    
    gettimeofday(&tv, NULL);
    curtime = tv.tv_sec;
    
    strftime(time_buffer, 30, "%Y-%m-%d %H:%M:%S", localtime(&curtime));
    
    fprintf(log_file, "[%s.%06ld] [LOG] ", time_buffer, tv.tv_usec);
    
    va_list args;
    va_start(args, format);
    vfprintf(log_file, format, args);
    va_end(args);
    
    fprintf(log_file, "\n");
    fflush(log_file);
}

void close_logging() {
    if (log_file) {
        fclose(log_file);
        log_file = NULL;
    }
}

int should_drop_packet(double loss_rate) {
    if (loss_rate <= 0.0) return 0;
    return ((double)rand() / RAND_MAX) < loss_rate;
}
                                      //############## LLM Generated Code Begins ##############


void send_packet(struct connection* conn, struct sham_packet* packet, int data_len) {
    // Convert to network byte order
    packet->header.seq_num = htonl(packet->header.seq_num);
    packet->header.ack_num = htonl(packet->header.ack_num);
    packet->header.flags = htons(packet->header.flags);
    packet->header.window_size = htons(packet->header.window_size);
    
    int total_len = sizeof(struct sham_header) + data_len;
    sendto(conn->sockfd, packet, total_len, 0, 
           (struct sockaddr*)&conn->addr, conn->addr_len);
    
    // Convert back to host byte order for local use
    packet->header.seq_num = ntohl(packet->header.seq_num);
    packet->header.ack_num = ntohl(packet->header.ack_num);
    packet->header.flags = ntohs(packet->header.flags);
    packet->header.window_size = ntohs(packet->header.window_size);
}

                                  //############## LLM Generated Code ends ##############


int receive_packet(struct connection* conn, struct sham_packet* packet) {
    int bytes_received = recvfrom(conn->sockfd, packet, sizeof(struct sham_packet), 0,
                                  (struct sockaddr*)&conn->addr, &conn->addr_len);
    
    if (bytes_received <= 0) return bytes_received;
    
    // Convert from network byte order
    packet->header.seq_num = ntohl(packet->header.seq_num);
    packet->header.ack_num = ntohl(packet->header.ack_num);
    packet->header.flags = ntohs(packet->header.flags);
    packet->header.window_size = ntohs(packet->header.window_size);
    
    // Simulate packet loss for DATA packets
    if (!(packet->header.flags & (SYN_FLAG | ACK_FLAG | FIN_FLAG)) || 
        (packet->header.flags == ACK_FLAG && bytes_received > (int)sizeof(struct sham_header))) {
        if (should_drop_packet(conn->loss_rate)) {
            log_event("DROP DATA SEQ=%u", packet->header.seq_num);
            return 0; // Simulate dropped packet
        }
    }
    
    return bytes_received;
}

                              //############## LLM Generated Code Begins ##############


void handle_timeout(struct connection* conn) {
    struct timeval current_time;
    gettimeofday(&current_time, NULL);
    
    for (int i = conn->window_start; i != conn->window_end; i = (i + 1) % SLIDING_WINDOW_SIZE) {
        if (!conn->send_window[i].acked) {
            long elapsed_ms = (current_time.tv_sec - conn->send_window[i].send_time.tv_sec) * 1000 +
                             (current_time.tv_usec - conn->send_window[i].send_time.tv_usec) / 1000;
            
            if (elapsed_ms >= RTO_MS) {
                log_event("TIMEOUT SEQ=%u", conn->send_window[i].packet.header.seq_num);
                log_event("RETX DATA SEQ=%u LEN=%d", 
                         conn->send_window[i].packet.header.seq_num,
                         conn->send_window[i].data_len);
                
                send_packet(conn, &conn->send_window[i].packet, conn->send_window[i].data_len);
                gettimeofday(&conn->send_window[i].send_time, NULL);
            }
        }
    }
}

                                          //############## LLM Generated Code ends ##############



void calculate_md5(const char* filename) {
                                      //############## LLM Generated Code Begins ##############

    FILE* file = fopen(filename, "rb");
    if (!file) {
        printf("MD5: Error opening file\n");
        return;
    }
    
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    if (!mdctx) {
        printf("MD5: Error creating context\n");
        fclose(file);
        return;
    }
    
    if (EVP_DigestInit_ex(mdctx, EVP_md5(), NULL) != 1) {
        printf("MD5: Error initializing digest\n");
        EVP_MD_CTX_free(mdctx);
        fclose(file);
        return;
    }
                                      //############## LLM Generated Code ends ##############

    
    unsigned char buffer[1024];
    int bytes_read;
    
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        if (EVP_DigestUpdate(mdctx, buffer, bytes_read) != 1) {
            printf("MD5: Error updating digest\n");
            EVP_MD_CTX_free(mdctx);
            fclose(file);
            return;
        }
    }
    
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len;
    
    if (EVP_DigestFinal_ex(mdctx, digest, &digest_len) != 1) {
        printf("MD5: Error finalizing digest\n");
        EVP_MD_CTX_free(mdctx);
        fclose(file);
        return;
    }
    
    printf("MD5: ");
    for (unsigned int i = 0; i < digest_len; i++) {
        printf("%02x", digest[i]);
    }
    printf("\n");
    
    EVP_MD_CTX_free(mdctx);
    fclose(file);
}