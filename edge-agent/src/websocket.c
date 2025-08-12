#include "noiseguard.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static int websocket_server_fd = -1;
static pthread_t websocket_thread;
static volatile int websocket_running = 0;

// Simple WebSocket implementation
static void send_websocket_frame(int client_fd, const char *data) {
    size_t data_len = strlen(data);
    char frame[data_len + 10];
    
    frame[0] = 0x81; // FIN + text frame
    
    if (data_len < 126) {
        frame[1] = data_len;
        memcpy(frame + 2, data, data_len);
        send(client_fd, frame, data_len + 2, 0);
    } else if (data_len < 65536) {
        frame[1] = 126;
        frame[2] = (data_len >> 8) & 0xFF;
        frame[3] = data_len & 0xFF;
        memcpy(frame + 4, data, data_len);
        send(client_fd, frame, data_len + 4, 0);
    }
    // For simplicity, not handling frames > 65535 bytes
}

static int websocket_handshake(int client_fd, const char *request) {
    // Extract WebSocket key from request
    const char *key_start = strstr(request, "Sec-WebSocket-Key: ");
    if (!key_start) return -1;
    
    key_start += 19; // Length of "Sec-WebSocket-Key: "
    const char *key_end = strstr(key_start, "\r\n");
    if (!key_end) return -1;
    
    char key[256];
    size_t key_len = key_end - key_start;
    strncpy(key, key_start, key_len);
    key[key_len] = '\0';
    
    // Create WebSocket accept key (simplified - in production use proper SHA1)
    char response[1024];
    snprintf(response, sizeof(response),
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: %s\r\n"
        "\r\n", key); // Simplified - should compute proper hash
    
    send(client_fd, response, strlen(response), 0);
    return 0;
}

static void handle_websocket_client(int client_fd) {
    char buffer[4096];
    
    // Read HTTP upgrade request
    int bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        close(client_fd);
        return;
    }
    
    buffer[bytes_read] = '\0';
    
    // Perform WebSocket handshake
    if (websocket_handshake(client_fd, buffer) != 0) {
        close(client_fd);
        return;
    }
    
    log_message("INFO", "WebSocket client connected");
    
    // Send periodic updates
    time_t last_update = 0;
    while (websocket_running) {
        time_t now = time(NULL);
        
        if (now - last_update >= 1) { // Update every second
            // Get latest sample
            audio_sample_t *samples;
            pthread_mutex_lock(&g_db_mutex);
            int count = get_recent_samples(&samples, 1);
            pthread_mutex_unlock(&g_db_mutex);
            
            if (count > 0) {
                cJSON *json = cJSON_CreateObject();
                cJSON_AddStringToObject(json, "type", "sample");
                cJSON_AddNumberToObject(json, "timestamp", samples[0].timestamp);
                cJSON_AddNumberToObject(json, "db", samples[0].db);
                cJSON_AddNumberToObject(json, "peak", samples[0].peak);
                
                char *json_str = cJSON_Print(json);
                send_websocket_frame(client_fd, json_str);
                
                free(json_str);
                cJSON_Delete(json);
                free(samples);
            }
            
            last_update = now;
        }
        
        usleep(100000); // 100ms
    }
    
    close(client_fd);
    log_message("INFO", "WebSocket client disconnected");
}

static void *websocket_server_thread(void *arg) {
    (void)arg;
    
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    
    pthread_mutex_lock(&g_config_mutex);
    int port = g_config.websocket_port;
    pthread_mutex_unlock(&g_config_mutex);
    
    websocket_server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (websocket_server_fd < 0) {
        log_message("ERROR", "Failed to create WebSocket server socket");
        return NULL;
    }
    
    int opt = 1;
    setsockopt(websocket_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(websocket_server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        log_message("ERROR", "Failed to bind WebSocket server to port %d", port);
        close(websocket_server_fd);
        websocket_server_fd = -1;
        return NULL;
    }
    
    if (listen(websocket_server_fd, 5) < 0) {
        log_message("ERROR", "Failed to listen on WebSocket server");
        close(websocket_server_fd);
        websocket_server_fd = -1;
        return NULL;
    }
    
    log_message("INFO", "WebSocket server listening on port %d", port);
    
    while (websocket_running) {
        fd_set readfds;
        struct timeval timeout;
        
        FD_ZERO(&readfds);
        FD_SET(websocket_server_fd, &readfds);
        
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;
        
        int activity = select(websocket_server_fd + 1, &readfds, NULL, NULL, &timeout);
        
        if (activity > 0 && FD_ISSET(websocket_server_fd, &readfds)) {
            int client_fd = accept(websocket_server_fd, (struct sockaddr*)&client_addr, &client_len);
            if (client_fd >= 0) {
                // Handle client in a separate thread
                pthread_t client_thread;
                pthread_create(&client_thread, NULL, (void*(*)(void*))handle_websocket_client, (void*)(intptr_t)client_fd);
                pthread_detach(client_thread);
            }
        }
    }
    
    if (websocket_server_fd >= 0) {
        close(websocket_server_fd);
        websocket_server_fd = -1;
    }
    
    return NULL;
}

int start_websocket_server() {
    websocket_running = 1;
    
    if (pthread_create(&websocket_thread, NULL, websocket_server_thread, NULL) != 0) {
        log_message("ERROR", "Failed to create WebSocket server thread");
        websocket_running = 0;
        return -1;
    }
    
    return 0;
}

void stop_websocket_server() {
    if (websocket_running) {
        websocket_running = 0;
        
        if (websocket_server_fd >= 0) {
            close(websocket_server_fd);
            websocket_server_fd = -1;
        }
        
        pthread_join(websocket_thread, NULL);
        log_message("INFO", "WebSocket server stopped");
    }
}
