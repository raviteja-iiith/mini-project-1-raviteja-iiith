#include "sham.h"

int chat_mode = 0;
char output_filename[MAX_FILENAME_LEN] = "received_file";

int establish_connection_server(struct connection* conn) {
    struct sham_packet packet;
    
    // Wait for SYN
    int bytes_received = receive_packet(conn, &packet);
    if (bytes_received <= 0 || !(packet.header.flags & SYN_FLAG)) {
        return -1;
    }
    
    log_event("RCV SYN SEQ=%u", packet.header.seq_num);
    conn->recv_seq = packet.header.seq_num + 1;
    conn->state = SYN_RECEIVED;
    
    // Send SYN-ACK
    memset(&packet, 0, sizeof(packet));
    packet.header.seq_num = conn->send_seq;
    packet.header.ack_num = conn->recv_seq;
    packet.header.flags = SYN_FLAG | ACK_FLAG;
    packet.header.window_size = MAX_BUFFER_SIZE;
    
    log_event("SND SYN-ACK SEQ=%u ACK=%u", packet.header.seq_num, packet.header.ack_num);
    send_packet(conn, &packet, 0);
    conn->send_seq++;
    
    // Wait for ACK
    bytes_received = receive_packet(conn, &packet);
    if (bytes_received <= 0 || !(packet.header.flags & ACK_FLAG) ||
        packet.header.ack_num != conn->send_seq) {
        return -1;
    }
    
    log_event("RCV ACK FOR SYN");
    conn->state = ESTABLISHED;
    return 0;
}

void receive_file(struct connection* conn, const char* filename) {
    FILE* file = fopen(filename, "wb");
    if (!file) {
        fprintf(stderr, "Error creating output file: %s\n", filename);
        return;
    }
    
    struct sham_packet packet;
    uint32_t expected_seq = conn->recv_seq;
   // char buffer[MAX_BUFFER_SIZE];
    int buffer_pos = 0;
    
    while (1) {
        int bytes_received = receive_packet(conn, &packet);
        if (bytes_received <= 0) {
            usleep(1000);
            continue;
        }
        
        if (packet.header.flags & FIN_FLAG) {
            log_event("RCV FIN SEQ=%u", packet.header.seq_num);
            
            // Send ACK for FIN
            struct sham_packet ack_packet;
            memset(&ack_packet, 0, sizeof(ack_packet));
            ack_packet.header.seq_num = conn->send_seq;
            ack_packet.header.ack_num = packet.header.seq_num + 1;
            ack_packet.header.flags = ACK_FLAG;
            ack_packet.header.window_size = MAX_BUFFER_SIZE - buffer_pos;
            
            log_event("SND ACK FOR FIN");
            send_packet(conn, &ack_packet, 0);
            
            // Send our FIN
            memset(&ack_packet, 0, sizeof(ack_packet));
            ack_packet.header.seq_num = conn->send_seq;
            ack_packet.header.flags = FIN_FLAG;
            ack_packet.header.window_size = MAX_BUFFER_SIZE;
            
            log_event("SND FIN SEQ=%u", ack_packet.header.seq_num);
            send_packet(conn, &ack_packet, 0);
            
            // Wait for final ACK
            struct timeval timeout;
            fd_set read_fds;
            FD_ZERO(&read_fds);
            FD_SET(conn->sockfd, &read_fds);
            timeout.tv_sec = 2;
            timeout.tv_usec = 0;
            
            if (select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout) > 0) {
                if (receive_packet(conn, &ack_packet) > 0) {
                    log_event("RCV ACK=%u", ack_packet.header.ack_num);
                }
            }
            break;
        }
        
        if (bytes_received > (int)sizeof(struct sham_header)) {
            // Data packet
            int data_len = bytes_received - sizeof(struct sham_header);
            log_event("RCV DATA SEQ=%u LEN=%d", packet.header.seq_num, data_len);
                                          //############## LLM Generated Code Begins ##############

            
            if (packet.header.seq_num == expected_seq) {
                // In-order packet
                fwrite(packet.data, 1, data_len, file);
                expected_seq += data_len;
                buffer_pos = (buffer_pos + data_len) % MAX_BUFFER_SIZE;
                
                // Send cumulative ACK
                struct sham_packet ack_packet;
                memset(&ack_packet, 0, sizeof(ack_packet));
                ack_packet.header.seq_num = conn->send_seq;
                ack_packet.header.ack_num = expected_seq;
                ack_packet.header.flags = ACK_FLAG;
                ack_packet.header.window_size = MAX_BUFFER_SIZE - buffer_pos;
                
                log_event("SND ACK=%u WIN=%u", ack_packet.header.ack_num, ack_packet.header.window_size);
                send_packet(conn, &ack_packet, 0);
            } else {
                // Out-of-order packet - send duplicate ACK
                struct sham_packet ack_packet;
                memset(&ack_packet, 0, sizeof(ack_packet));
                ack_packet.header.seq_num = conn->send_seq;
                ack_packet.header.ack_num = expected_seq;
                ack_packet.header.flags = ACK_FLAG;
                ack_packet.header.window_size = MAX_BUFFER_SIZE - buffer_pos;
                
                log_event("SND ACK=%u WIN=%u", ack_packet.header.ack_num, ack_packet.header.window_size);
                send_packet(conn, &ack_packet, 0);
            }

                                          //############## LLM Generated Code ends ##############

        }
    }
    
    fclose(file);
}

void chat_server(struct connection* conn) {
    fd_set read_fds;
    char input_buffer[MAX_DATA_SIZE];
    struct sham_packet packet;
    
    printf("Connected! Type /quit to exit.\n");
    
    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(STDIN_FILENO, &read_fds);
        FD_SET(conn->sockfd, &read_fds);
        
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000; // 100ms
        
        int activity = select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout);
                                      //############## LLM Generated Code Begins ##############

        
        if (activity > 0) {
            // Check for keyboard input
            if (FD_ISSET(STDIN_FILENO, &read_fds)) {
                if (fgets(input_buffer, sizeof(input_buffer), stdin) != NULL) {
                    // Remove newline
                    input_buffer[strcspn(input_buffer, "\n")] = 0;
                    
                    if (strcmp(input_buffer, "/quit") == 0) {
                        break;
                    }
                    
                    // Send message
                    memset(&packet, 0, sizeof(packet));
                    packet.header.seq_num = conn->send_seq;
                    packet.header.flags = 0;
                    packet.header.window_size = MAX_BUFFER_SIZE;
                    strcpy(packet.data, input_buffer);
                    
                    int msg_len = strlen(input_buffer);
                    log_event("SND DATA SEQ=%u LEN=%d", packet.header.seq_num, msg_len);
                    send_packet(conn, &packet, msg_len);
                    conn->send_seq += msg_len;
                }
            }
                                          //############## LLM Generated Code Begins ##############

            // Check for network data
            if (FD_ISSET(conn->sockfd, &read_fds)) {
                int bytes_received = receive_packet(conn, &packet);
                if (bytes_received > 0) {
                    if (packet.header.flags & FIN_FLAG) {
                        log_event("RCV FIN SEQ=%u", packet.header.seq_num);
                        break;
                    } else if (bytes_received > (int)sizeof(struct sham_header)) {
                        // Data packet
                        int data_len = bytes_received - sizeof(struct sham_header);
                        packet.data[data_len] = '\0';
                        printf("Peer: %s\n", packet.data);
                        
                        log_event("RCV DATA SEQ=%u LEN=%d", packet.header.seq_num, data_len);
                        
                        // Send ACK
                        struct sham_packet ack_packet;
                        memset(&ack_packet, 0, sizeof(ack_packet));
                        ack_packet.header.seq_num = conn->send_seq;
                        ack_packet.header.ack_num = packet.header.seq_num + data_len;
                        ack_packet.header.flags = ACK_FLAG;
                        ack_packet.header.window_size = MAX_BUFFER_SIZE;
                        
                        log_event("SND ACK=%u WIN=%u", ack_packet.header.ack_num, ack_packet.header.window_size);
                        send_packet(conn, &ack_packet, 0);
                    }
                }
            }
        }
        
        handle_timeout(conn);
    }
}

void close_connection_server(struct connection* conn) {
    struct sham_packet packet;
    
    // Send FIN
    memset(&packet, 0, sizeof(packet));
    packet.header.seq_num = conn->send_seq;
    packet.header.flags = FIN_FLAG;
    packet.header.window_size = MAX_BUFFER_SIZE;
    
    log_event("SND FIN SEQ=%u", packet.header.seq_num);
    send_packet(conn, &packet, 0);
    
    // Wait for ACK
    fd_set read_fds;
    struct timeval timeout;
    FD_ZERO(&read_fds);
    FD_SET(conn->sockfd, &read_fds);
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
                                  //############## LLM Generated Code Begins ##############

    
    if (select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout) > 0) {
        if (receive_packet(conn, &packet) > 0 && (packet.header.flags & ACK_FLAG)) {
            log_event("RCV ACK=%u", packet.header.ack_num);
        }
    }
                                  //############## LLM Generated Code ends ##############

    
    conn->state = CLOSED;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <port> [--chat] [loss_rate]\n", argv[0]);
        return 1;
    }
    
    init_logging();
    if (logging_enabled) {
        log_file = fopen("server_log.txt", "w");
    }
    
    srand(time(NULL));
    
    int port = atoi(argv[1]);
    double loss_rate = 0.0;
    
    // Parse command line arguments
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--chat") == 0) {
            chat_mode = 1;
        } else {
            loss_rate = atof(argv[i]);
        }
    }
    
    struct connection conn;
    memset(&conn, 0, sizeof(conn));
    conn.loss_rate = loss_rate;
    
    // Create socket
    conn.sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (conn.sockfd < 0) {
        perror("socket");
        return 1;
    }
    
    // Set up server address
    memset(&conn.addr, 0, sizeof(conn.addr));
    conn.addr.sin_family = AF_INET;
    conn.addr.sin_addr.s_addr = INADDR_ANY;
    conn.addr.sin_port = htons(port);
    conn.addr_len = sizeof(conn.addr);
    
    // Bind socket
    if (bind(conn.sockfd, (struct sockaddr*)&conn.addr, conn.addr_len) < 0) {
        perror("bind");
        close(conn.sockfd);
        return 1;
    }
    
    printf("Server listening on port %d\n", port);
    
    // Initialize sequence numbers
    conn.send_seq = rand() % 1000 + 5000;
    conn.recv_window_size = MAX_BUFFER_SIZE;
    conn.send_window_size = MAX_BUFFER_SIZE;
    conn.state = LISTEN;
    
    // Wait for connection
    if (establish_connection_server(&conn) != 0) {
        fprintf(stderr, "Failed to establish connection\n");
        close(conn.sockfd);
        close_logging();
        return 1;
    }
    
    if (chat_mode) {
        chat_server(&conn);
        close_connection_server(&conn);
    } else {
        receive_file(&conn, output_filename);
        calculate_md5(output_filename);
    }
    
    close(conn.sockfd);
    close_logging();
    return 0;
}