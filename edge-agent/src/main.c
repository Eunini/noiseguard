#include "noiseguard.h"

// Global variables
noiseguard_config_t g_config;
sqlite3 *g_db = NULL;
volatile int g_running = 1;
pthread_mutex_t g_config_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t g_db_mutex = PTHREAD_MUTEX_INITIALIZER;

int main(int argc, char *argv[]) {
    const char *config_path = "/etc/noiseguard/noiseguard.json";
    
    // Parse command line arguments
    if (argc > 1) {
        config_path = argv[1];
    }
    
    // Set up signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Load configuration
    if (load_config(config_path) != 0) {
        fprintf(stderr, "Failed to load configuration from %s\n", config_path);
        return 1;
    }
    
    log_message("INFO", "NoiseGuard starting...");
    
    // Initialize database
    if (init_database() != 0) {
        log_message("ERROR", "Failed to initialize database");
        return 1;
    }
    
    // Initialize audio system
    if (init_audio() != 0) {
        log_message("ERROR", "Failed to initialize audio system");
        cleanup_database();
        return 1;
    }
    
    // Start REST API server
    if (start_rest_api() != 0) {
        log_message("ERROR", "Failed to start REST API server");
        cleanup_audio();
        cleanup_database();
        return 1;
    }
    
    // Start WebSocket server
    if (start_websocket_server() != 0) {
        log_message("ERROR", "Failed to start WebSocket server");
        stop_rest_api();
        cleanup_audio();
        cleanup_database();
        return 1;
    }
    
    // Start audio capture
    if (start_audio_capture() != 0) {
        log_message("ERROR", "Failed to start audio capture");
        stop_websocket_server();
        stop_rest_api();
        cleanup_audio();
        cleanup_database();
        return 1;
    }
    
    log_message("INFO", "NoiseGuard started successfully");
    log_message("INFO", "REST API available on port %d", g_config.api_port);
    log_message("INFO", "WebSocket server on port %d", g_config.websocket_port);
    
    // Main loop
    while (g_running) {
        sleep(1);
        
        // Check for config file changes (hot reload)
        static time_t last_config_check = 0;
        time_t now = time(NULL);
        if (now - last_config_check > 5) { // Check every 5 seconds
            reload_config();
            last_config_check = now;
        }
    }
    
    log_message("INFO", "NoiseGuard shutting down...");
    
    // Cleanup
    stop_audio_capture();
    stop_websocket_server();
    stop_rest_api();
    cleanup_audio();
    cleanup_database();
    cleanup_config();
    
    log_message("INFO", "NoiseGuard stopped");
    
    return 0;
}

void signal_handler(int signum) {
    log_message("INFO", "Received signal %d, shutting down...", signum);
    g_running = 0;
}
