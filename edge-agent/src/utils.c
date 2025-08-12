#include "noiseguard.h"
#include <stdarg.h>
#include <sys/stat.h>

void log_message(const char *level, const char *format, ...) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
    
    va_list args;
    va_start(args, format);
    
    // Print to stdout/stderr
    fprintf(strcmp(level, "ERROR") == 0 ? stderr : stdout, 
            "[%s] %s: ", timestamp, level);
    vfprintf(strcmp(level, "ERROR") == 0 ? stderr : stdout, format, args);
    fprintf(strcmp(level, "ERROR") == 0 ? stderr : stdout, "\n");
    
    // Also log to database if available
    if (g_db) {
        char message[1024];
        vsnprintf(message, sizeof(message), format, args);
        
        const char *sql = "INSERT INTO audit_logs (timestamp, message) VALUES (?, ?)";
        sqlite3_stmt *stmt;
        
        pthread_mutex_lock(&g_db_mutex);
        int rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
        if (rc == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, now);
            
            char full_message[1100];
            snprintf(full_message, sizeof(full_message), "[%s] %s", level, message);
            sqlite3_bind_text(stmt, 2, full_message, -1, SQLITE_STATIC);
            
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        pthread_mutex_unlock(&g_db_mutex);
    }
    
    va_end(args);
}

double rms_to_db(double rms) {
    if (rms <= 0.0) {
        return -96.0; // Minimum dB level
    }
    
    double db = 20.0 * log10(rms);
    
    // Apply reference adjustment (assuming 1.0 = 0 dBFS)
    // Common adjustment for microphone input
    db += 94.0; // Assumes 1.0 RMS = 94 dB SPL
    
    return db;
}

time_t get_timestamp() {
    return time(NULL);
}

// Create directory recursively
int create_directory(const char *path) {
    char tmp[256];
    char *p = NULL;
    size_t len;
    
    snprintf(tmp, sizeof(tmp), "%s", path);
    len = strlen(tmp);
    
    if (tmp[len - 1] == '/') {
        tmp[len - 1] = 0;
    }
    
    for (p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    
    return mkdir(tmp, 0755);
}

// Ensure database directory exists
int ensure_db_directory() {
    pthread_mutex_lock(&g_config_mutex);
    char *db_path = strdup(g_config.db_path);
    pthread_mutex_unlock(&g_config_mutex);
    
    // Extract directory from db path
    char *last_slash = strrchr(db_path, '/');
    if (last_slash) {
        *last_slash = '\0';
        
        struct stat st = {0};
        if (stat(db_path, &st) == -1) {
            if (create_directory(db_path) != 0) {
                log_message("ERROR", "Failed to create database directory: %s", db_path);
                free(db_path);
                return -1;
            }
            log_message("INFO", "Created database directory: %s", db_path);
        }
    }
    
    free(db_path);
    return 0;
}
