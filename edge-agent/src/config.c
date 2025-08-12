#include "noiseguard.h"

static time_t config_last_modified = 0;
static char config_file_path[256] = {0};

int load_config(const char *config_path) {
    FILE *file = fopen(config_path, "r");
    if (!file) {
        log_message("ERROR", "Cannot open config file: %s", config_path);
        return -1;
    }
    
    // Store config file path for hot reload
    strncpy(config_file_path, config_path, sizeof(config_file_path) - 1);
    
    // Get file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    // Read file content
    char *content = malloc(file_size + 1);
    if (!content) {
        fclose(file);
        return -1;
    }
    
    fread(content, 1, file_size, file);
    content[file_size] = '\0';
    fclose(file);
    
    // Parse JSON
    cJSON *json = cJSON_Parse(content);
    free(content);
    
    if (!json) {
        log_message("ERROR", "Invalid JSON in config file");
        return -1;
    }
    
    pthread_mutex_lock(&g_config_mutex);
    
    // Load configuration values with defaults
    cJSON *item;
    
    item = cJSON_GetObjectItem(json, "sample_rate");
    g_config.sample_rate = item ? item->valueint : 44100;
    
    item = cJSON_GetObjectItem(json, "frames_per_buffer");
    g_config.frames_per_buffer = item ? item->valueint : 512;
    
    item = cJSON_GetObjectItem(json, "threshold_db");
    g_config.threshold_db = item ? item->valuedouble : 60.0;
    
    item = cJSON_GetObjectItem(json, "min_event_duration_ms");
    g_config.min_event_duration_ms = item ? item->valueint : 1000;
    
    item = cJSON_GetObjectItem(json, "max_event_duration_ms");
    g_config.max_event_duration_ms = item ? item->valueint : 300000;
    
    item = cJSON_GetObjectItem(json, "data_retention_days");
    g_config.data_retention_days = item ? item->valueint : 30;
    
    item = cJSON_GetObjectItem(json, "api_port");
    g_config.api_port = item ? item->valueint : 8080;
    
    item = cJSON_GetObjectItem(json, "websocket_port");
    g_config.websocket_port = item ? item->valueint : 8081;
    
    item = cJSON_GetObjectItem(json, "db_path");
    if (item && item->valuestring) {
        strncpy(g_config.db_path, item->valuestring, sizeof(g_config.db_path) - 1);
    } else {
        strcpy(g_config.db_path, "/var/lib/noiseguard/noiseguard.db");
    }
    
    item = cJSON_GetObjectItem(json, "log_level");
    if (item && item->valuestring) {
        strncpy(g_config.log_level, item->valuestring, sizeof(g_config.log_level) - 1);
    } else {
        strcpy(g_config.log_level, "INFO");
    }
    
    // Email configuration
    item = cJSON_GetObjectItem(json, "enable_email_alerts");
    g_config.enable_email_alerts = item ? cJSON_IsTrue(item) : 0;
    
    item = cJSON_GetObjectItem(json, "email_smtp_server");
    if (item && item->valuestring) {
        strncpy(g_config.email_smtp_server, item->valuestring, sizeof(g_config.email_smtp_server) - 1);
    }
    
    item = cJSON_GetObjectItem(json, "email_smtp_port");
    g_config.email_smtp_port = item ? item->valueint : 587;
    
    item = cJSON_GetObjectItem(json, "email_username");
    if (item && item->valuestring) {
        strncpy(g_config.email_username, item->valuestring, sizeof(g_config.email_username) - 1);
    }
    
    item = cJSON_GetObjectItem(json, "email_password");
    if (item && item->valuestring) {
        strncpy(g_config.email_password, item->valuestring, sizeof(g_config.email_password) - 1);
    }
    
    item = cJSON_GetObjectItem(json, "email_to");
    if (item && item->valuestring) {
        strncpy(g_config.email_to, item->valuestring, sizeof(g_config.email_to) - 1);
    }
    
    pthread_mutex_unlock(&g_config_mutex);
    
    cJSON_Delete(json);
    
    // Update last modified time
    struct stat st;
    if (stat(config_path, &st) == 0) {
        config_last_modified = st.st_mtime;
    }
    
    log_message("INFO", "Configuration loaded from %s", config_path);
    return 0;
}

int reload_config() {
    if (strlen(config_file_path) == 0) {
        return 0; // No config file loaded yet
    }
    
    struct stat st;
    if (stat(config_file_path, &st) != 0) {
        return -1; // File not accessible
    }
    
    if (st.st_mtime > config_last_modified) {
        log_message("INFO", "Config file changed, reloading...");
        return load_config(config_file_path);
    }
    
    return 0; // No change
}

void cleanup_config() {
    pthread_mutex_destroy(&g_config_mutex);
}
