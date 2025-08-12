#include "noiseguard.h"

static const char *create_tables_sql = 
    "CREATE TABLE IF NOT EXISTS samples ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  timestamp INTEGER NOT NULL,"
    "  rms REAL NOT NULL,"
    "  db REAL NOT NULL,"
    "  peak REAL NOT NULL,"
    "  INDEX(timestamp)"
    ");"
    
    "CREATE TABLE IF NOT EXISTS events ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  start_ts INTEGER NOT NULL,"
    "  end_ts INTEGER NOT NULL,"
    "  duration_ms INTEGER NOT NULL,"
    "  max_db REAL NOT NULL,"
    "  avg_db REAL NOT NULL,"
    "  notified INTEGER DEFAULT 0,"
    "  INDEX(start_ts)"
    ");"
    
    "CREATE TABLE IF NOT EXISTS config ("
    "  key TEXT PRIMARY KEY,"
    "  value TEXT NOT NULL"
    ");"
    
    "CREATE TABLE IF NOT EXISTS audit_logs ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  timestamp INTEGER NOT NULL,"
    "  message TEXT NOT NULL,"
    "  INDEX(timestamp)"
    ");";

int init_database() {
    char *err_msg = NULL;
    int rc;
    
    pthread_mutex_lock(&g_config_mutex);
    const char *db_path = g_config.db_path;
    pthread_mutex_unlock(&g_config_mutex);
    
    rc = sqlite3_open(db_path, &g_db);
    if (rc != SQLITE_OK) {
        log_message("ERROR", "Cannot open database: %s", sqlite3_errmsg(g_db));
        sqlite3_close(g_db);
        g_db = NULL;
        return -1;
    }
    
    // Enable WAL mode for better concurrent access
    rc = sqlite3_exec(g_db, "PRAGMA journal_mode=WAL;", NULL, NULL, &err_msg);
    if (rc != SQLITE_OK) {
        log_message("WARNING", "Failed to enable WAL mode: %s", err_msg);
        sqlite3_free(err_msg);
    }
    
    // Create tables
    rc = sqlite3_exec(g_db, create_tables_sql, NULL, NULL, &err_msg);
    if (rc != SQLITE_OK) {
        log_message("ERROR", "Failed to create tables: %s", err_msg);
        sqlite3_free(err_msg);
        sqlite3_close(g_db);
        g_db = NULL;
        return -1;
    }
    
    log_message("INFO", "Database initialized: %s", db_path);
    
    // Start cleanup thread for old data
    pthread_t cleanup_thread;
    pthread_create(&cleanup_thread, NULL, database_cleanup_thread, NULL);
    pthread_detach(cleanup_thread);
    
    return 0;
}

int insert_sample(const audio_sample_t *sample) {
    if (!g_db) return -1;
    
    const char *sql = "INSERT INTO samples (timestamp, rms, db, peak) VALUES (?, ?, ?, ?)";
    sqlite3_stmt *stmt;
    int rc;
    
    rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        log_message("ERROR", "Failed to prepare sample insert: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    
    sqlite3_bind_int64(stmt, 1, sample->timestamp);
    sqlite3_bind_double(stmt, 2, sample->rms);
    sqlite3_bind_double(stmt, 3, sample->db);
    sqlite3_bind_double(stmt, 4, sample->peak);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    if (rc != SQLITE_DONE) {
        log_message("ERROR", "Failed to insert sample: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    
    return 0;
}

int insert_event(const noise_event_t *event) {
    if (!g_db) return -1;
    
    const char *sql = "INSERT INTO events (start_ts, end_ts, duration_ms, max_db, avg_db, notified) "
                     "VALUES (?, ?, ?, ?, ?, ?)";
    sqlite3_stmt *stmt;
    int rc;
    
    rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        log_message("ERROR", "Failed to prepare event insert: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    
    sqlite3_bind_int64(stmt, 1, event->start_ts);
    sqlite3_bind_int64(stmt, 2, event->end_ts);
    sqlite3_bind_int(stmt, 3, event->duration_ms);
    sqlite3_bind_double(stmt, 4, event->max_db);
    sqlite3_bind_double(stmt, 5, event->avg_db);
    sqlite3_bind_int(stmt, 6, event->notified);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    if (rc != SQLITE_DONE) {
        log_message("ERROR", "Failed to insert event: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    
    return 0;
}

int get_recent_samples(audio_sample_t **samples, int count) {
    if (!g_db) return -1;
    
    const char *sql = "SELECT timestamp, rms, db, peak FROM samples "
                     "ORDER BY timestamp DESC LIMIT ?";
    sqlite3_stmt *stmt;
    int rc;
    
    rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        log_message("ERROR", "Failed to prepare samples query: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    
    sqlite3_bind_int(stmt, 1, count);
    
    *samples = malloc(count * sizeof(audio_sample_t));
    if (!*samples) {
        sqlite3_finalize(stmt);
        return -1;
    }
    
    int i = 0;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW && i < count) {
        (*samples)[i].timestamp = sqlite3_column_int64(stmt, 0);
        (*samples)[i].rms = sqlite3_column_double(stmt, 1);
        (*samples)[i].db = sqlite3_column_double(stmt, 2);
        (*samples)[i].peak = sqlite3_column_double(stmt, 3);
        i++;
    }
    
    sqlite3_finalize(stmt);
    
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        log_message("ERROR", "Failed to query samples: %s", sqlite3_errmsg(g_db));
        free(*samples);
        return -1;
    }
    
    return i;
}

int get_recent_events(noise_event_t **events, int count) {
    if (!g_db) return -1;
    
    const char *sql = "SELECT id, start_ts, end_ts, duration_ms, max_db, avg_db, notified "
                     "FROM events ORDER BY start_ts DESC LIMIT ?";
    sqlite3_stmt *stmt;
    int rc;
    
    rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        log_message("ERROR", "Failed to prepare events query: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    
    sqlite3_bind_int(stmt, 1, count);
    
    *events = malloc(count * sizeof(noise_event_t));
    if (!*events) {
        sqlite3_finalize(stmt);
        return -1;
    }
    
    int i = 0;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW && i < count) {
        (*events)[i].id = sqlite3_column_int(stmt, 0);
        (*events)[i].start_ts = sqlite3_column_int64(stmt, 1);
        (*events)[i].end_ts = sqlite3_column_int64(stmt, 2);
        (*events)[i].duration_ms = sqlite3_column_int(stmt, 3);
        (*events)[i].max_db = sqlite3_column_double(stmt, 4);
        (*events)[i].avg_db = sqlite3_column_double(stmt, 5);
        (*events)[i].notified = sqlite3_column_int(stmt, 6);
        i++;
    }
    
    sqlite3_finalize(stmt);
    
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        log_message("ERROR", "Failed to query events: %s", sqlite3_errmsg(g_db));
        free(*events);
        return -1;
    }
    
    return i;
}

void *database_cleanup_thread(void *arg) {
    (void)arg;
    
    while (g_running) {
        sleep(3600); // Run every hour
        
        pthread_mutex_lock(&g_config_mutex);
        int retention_days = g_config.data_retention_days;
        pthread_mutex_unlock(&g_config_mutex);
        
        time_t cutoff_time = time(NULL) - (retention_days * 24 * 3600);
        
        pthread_mutex_lock(&g_db_mutex);
        
        // Clean up old samples
        const char *cleanup_samples_sql = "DELETE FROM samples WHERE timestamp < ?";
        sqlite3_stmt *stmt;
        int rc = sqlite3_prepare_v2(g_db, cleanup_samples_sql, -1, &stmt, NULL);
        if (rc == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, cutoff_time);
            rc = sqlite3_step(stmt);
            int deleted = sqlite3_changes(g_db);
            sqlite3_finalize(stmt);
            
            if (deleted > 0) {
                log_message("INFO", "Cleaned up %d old samples", deleted);
            }
        }
        
        // Clean up old events
        const char *cleanup_events_sql = "DELETE FROM events WHERE start_ts < ?";
        rc = sqlite3_prepare_v2(g_db, cleanup_events_sql, -1, &stmt, NULL);
        if (rc == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, cutoff_time);
            rc = sqlite3_step(stmt);
            int deleted = sqlite3_changes(g_db);
            sqlite3_finalize(stmt);
            
            if (deleted > 0) {
                log_message("INFO", "Cleaned up %d old events", deleted);
            }
        }
        
        // Clean up old audit logs
        const char *cleanup_logs_sql = "DELETE FROM audit_logs WHERE timestamp < ?";
        rc = sqlite3_prepare_v2(g_db, cleanup_logs_sql, -1, &stmt, NULL);
        if (rc == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, cutoff_time);
            rc = sqlite3_step(stmt);
            int deleted = sqlite3_changes(g_db);
            sqlite3_finalize(stmt);
            
            if (deleted > 0) {
                log_message("INFO", "Cleaned up %d old audit logs", deleted);
            }
        }
        
        // Vacuum database to reclaim space
        sqlite3_exec(g_db, "VACUUM;", NULL, NULL, NULL);
        
        pthread_mutex_unlock(&g_db_mutex);
    }
    
    return NULL;
}

void cleanup_database() {
    if (g_db) {
        sqlite3_close(g_db);
        g_db = NULL;
        log_message("INFO", "Database closed");
    }
}
