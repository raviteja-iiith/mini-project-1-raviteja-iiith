#include "sham.h"

int chat_mode = 0;
char input_file[MAX_FILENAME_LEN] = {0};
char output_filename[MAX_FILENAME_LEN] = {0};

int establish_connection_client(struct connection* conn) {
    struct sham_packet packet;
    struct timeval timeout;
    fd_set read_fds;
    
    // Step 1: Send SYN
    memset(&packet, 0, sizeof(packet));
    packet.header.seq_num = conn->send_seq;
    packet.header.flags = SYN_FLAG;
    packet.header.window_size = MAX_BUFFER_SIZE;
    
    log_event("SND SYN SEQ=%u", packet.header.seq_num);
    send_packet(conn, &packet, 0);
    conn->state = SYN_SENT;
    
    // Step 2: Wait for SYN-ACK
    FD_ZERO(&read_fds);
    FD_SET(conn->sockfd, &read_fds);
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
    
    if (select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout) <= 0) {
        fprintf(stderr, "Connection timeout\n");
        return -1;
    }
    
    int bytes_received = receive_packet(conn, &packet);
    if (bytes_received <= 0) {
        fprintf(stderr, "Failed to receive SYN-ACK\n");
        return -1;
    }
    
    if (!(packet.header.flags & SYN_FLAG) || !(packet.header.flags & ACK_FLAG) ||
        packet.header.ack_num != conn->send_seq + 1) {
        fprintf(stderr, "Invalid SYN-ACK received\n");
        return -1;
    }
    
    log_event("RCV SYN SEQ=%u", packet.header.seq_num);
    conn->recv_seq = packet.header.seq_num + 1;
    conn->send_seq++;
    
    // Step 3: Send ACK
    memset(&packet, 0, sizeof(packet));
    packet.header.seq_num = conn->send_seq;
    packet.header.ack_num = conn->recv_seq;
    packet.header.flags = ACK_FLAG;
    packet.header.window_size = MAX_BUFFER_SIZE;
    
    log_event("SND ACK FOR SYN");
    send_packet(conn, &packet, 0);
    conn->state = ESTABLISHED;
    
    return 0;
}

void send_file(struct connection* conn, const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Error opening file: %s\n", filename);
        return;
    }
    
    char buffer[MAX_DATA_SIZE];
    int bytes_read;
    struct sham_packet packet;
    
    while ((bytes_read = fread(buffer, 1, MAX_DATA_SIZE, file)) > 0) {
        // Wait for available window space
        while (((conn->window_end + 1) % SLIDING_WINDOW_SIZE) == conn->window_start) {
            handle_timeout(conn);
            
            // Check for ACKs
            struct sham_packet ack_packet;
            if (receive_packet(conn, &ack_packet) > 0) {
                if (ack_packet.header.flags & ACK_FLAG) {
                    log_event("RCV ACK=%u", ack_packet.header.ack_num);
                    
                    // Update window based on cumulative ACK
                    while (conn->window_start != conn->window_end &&
                           conn->send_window[conn->window_start].packet.header.seq_num + 
                           conn->send_window[conn->window_start].data_len <= ack_packet.header.ack_num) {
                        conn->send_window[conn->window_start].acked = 1;
                        conn->window_start = (conn->window_start + 1) % SLIDING_WINDOW_SIZE;
                    }
                    
                    conn->send_window_size = ack_packet.header.window_size;
                }
            }
            usleep(1000); // Small delay to prevent busy waiting
        }
                                      //############## LLM Generated Code Begins ##############

        // Send data packet
        memset(&packet, 0, sizeof(packet));
        packet.header.seq_num = conn->send_seq;
        packet.header.flags = 0; // Data packet
        packet.header.window_size = MAX_BUFFER_SIZE - conn->recv_buffer_size;
        memcpy(packet.data, buffer, bytes_read);

                                          //############## LLM Generated Code ends ##############

                                      //############## LLM Generated Code Begins ##############

        // Add to sliding window
        int window_pos = conn->window_end;
        conn->send_window[window_pos].packet = packet;
        conn->send_window[window_pos].data_len = bytes_read;
        conn->send_window[window_pos].acked = 0;
        gettimeofday(&conn->send_window[window_pos].send_time, NULL);
        
        log_event("SND DATA SEQ=%u LEN=%d", packet.header.seq_num, bytes_read);
        send_packet(conn, &packet, bytes_read);
        
        conn->window_end = (conn->window_end + 1) % SLIDING_WINDOW_SIZE;
        conn->send_seq += bytes_read;
                                          //############## LLM Generated Code ends ##############

    }
    
    // Wait for all packets to be acknowledged
    while (conn->window_start != conn->window_end) {
        handle_timeout(conn);
        
        struct sham_packet ack_packet;
        if (receive_packet(conn, &ack_packet) > 0) {
            if (ack_packet.header.flags & ACK_FLAG) {
                log_event("RCV ACK=%u", ack_packet.header.ack_num);
                
                while (conn->window_start != conn->window_end &&
                       conn->send_window[conn->window_start].packet.header.seq_num + 
                       conn->send_window[conn->window_start].data_len <= ack_packet.header.ack_num) {
                    conn->send_window[conn->window_start].acked = 1;
                    conn->window_start = (conn->window_start + 1) % SLIDING_WINDOW_SIZE;
                }
            }
        }
        usleep(1000);
    }
    
    fclose(file);
}

                  //############## LLM Generated Code Begins ##############

void chat_client(struct connection* conn) {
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
                    }
                    if (bytes_received > (int)sizeof(struct sham_header)) {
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
                                   // ############## LLM Generated Code Ends ################

        }
        
        handle_timeout(conn);
    }
}


void close_connection(struct connection* conn, int is_initiator) {
    struct sham_packet packet;
    
    if (is_initiator) {
        // Send FIN
        memset(&packet, 0, sizeof(packet));
        packet.header.seq_num = conn->send_seq;
        packet.header.flags = FIN_FLAG;
        packet.header.window_size = MAX_BUFFER_SIZE;
        
        log_event("SND FIN SEQ=%u", packet.header.seq_num);
        send_packet(conn, &packet, 0);
        conn->state = FIN_WAIT_1;
        
        // Wait for ACK
        fd_set read_fds;
        struct timeval timeout;
        FD_ZERO(&read_fds);
        FD_SET(conn->sockfd, &read_fds);
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        
        if (select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout) > 0) {
            if (receive_packet(conn, &packet) > 0 && (packet.header.flags & ACK_FLAG)) {
                log_event("RCV ACK FOR FIN");
                conn->state = FIN_WAIT_2;
                
                // Wait for peer's FIN
                if (select(conn->sockfd + 1, &read_fds, NULL, NULL, &timeout) > 0) {
                    if (receive_packet(conn, &packet) > 0 && (packet.header.flags & FIN_FLAG)) {
                        log_event("RCV FIN SEQ=%u", packet.header.seq_num);
                        
                        // Send final ACK
                        memset(&packet, 0, sizeof(packet));
                        packet.header.seq_num = conn->send_seq + 1;
                        packet.header.ack_num = packet.header.seq_num + 1;
                        packet.header.flags = ACK_FLAG;
                        packet.header.window_size = MAX_BUFFER_SIZE;
                        
                        log_event("SND ACK FOR FIN");
                        send_packet(conn, &packet, 0);
                    }
                }
            }
        }
    }
    
    conn->state = CLOSED;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <server_ip> <server_port> [<input_file> <output_file_name>] [--chat] [loss_rate]\n", argv[0]);
        return 1;
    }
    
    init_logging();
    if (logging_enabled) {
        log_file = fopen("client_log.txt", "w");
    }
    
    srand(time(NULL));
    
    struct connection conn;
    memset(&conn, 0, sizeof(conn));
    
    // Parse command line arguments
    char* server_ip = argv[1];
    int server_port = atoi(argv[2]);
    double loss_rate = 0.0;
    
    int arg_idx = 3;
    while (arg_idx < argc) {
        if (strcmp(argv[arg_idx], "--chat") == 0) {
            chat_mode = 1;
            arg_idx++;
        } else if (arg_idx == argc - 1) {
            // Last argument could be loss_rate
            loss_rate = atof(argv[arg_idx]);
            arg_idx++;
        } else if (!chat_mode && arg_idx + 1 < argc) {
            // File transfer mode arguments
            strcpy(input_file, argv[arg_idx]);
            strcpy(output_filename, argv[arg_idx + 1]);
            arg_idx += 2;
        } else {
            arg_idx++;
        }
    }
    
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
    conn.addr.sin_port = htons(server_port);
    inet_pton(AF_INET, server_ip, &conn.addr.sin_addr);
    conn.addr_len = sizeof(conn.addr);
    
    // Initialize sequence numbers
    conn.send_seq = rand() % 1000 + 100;
    conn.recv_window_size = MAX_BUFFER_SIZE;
    conn.send_window_size = MAX_BUFFER_SIZE;
    
    // Establish connection
    if (establish_connection_client(&conn) != 0) {
        fprintf(stderr, "Failed to establish connection\n");
        close(conn.sockfd);
        close_logging();
        return 1;
    }
    
    if (chat_mode) {
        chat_client(&conn);
        close_connection(&conn, 1);
    } else {
        if (strlen(input_file) > 0) {
            send_file(&conn, input_file);
        }
        close_connection(&conn, 1);
    }
    
    close(conn.sockfd);
    close_logging();

    return 0;
}
