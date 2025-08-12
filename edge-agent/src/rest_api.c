#include "noiseguard.h"

static struct MHD_Daemon *daemon = NULL;

// HTTP response helper
static enum MHD_Result send_json_response(struct MHD_Connection *connection, 
                                         const char *json_str, int status_code) {
    struct MHD_Response *response;
    enum MHD_Result ret;
    
    response = MHD_create_response_from_buffer(strlen(json_str), 
                                              (void*)json_str, 
                                              MHD_RESPMEM_MUST_COPY);
    
    MHD_add_response_header(response, "Content-Type", "application/json");
    MHD_add_response_header(response, "Access-Control-Allow-Origin", "*");
    MHD_add_response_header(response, "Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    MHD_add_response_header(response, "Access-Control-Allow-Headers", "Content-Type");
    
    ret = MHD_queue_response(connection, status_code, response);
    MHD_destroy_response(response);
    
    return ret;
}

// Handle /status endpoint
static enum MHD_Result handle_status(struct MHD_Connection *connection) {
    cJSON *json = cJSON_CreateObject();
    cJSON *status = cJSON_CreateString("running");
    cJSON *timestamp = cJSON_CreateNumber(time(NULL));
    
    pthread_mutex_lock(&g_config_mutex);
    cJSON *config = cJSON_CreateObject();
    cJSON_AddNumberToObject(config, "threshold_db", g_config.threshold_db);
    cJSON_AddNumberToObject(config, "sample_rate", g_config.sample_rate);
    cJSON_AddNumberToObject(config, "api_port", g_config.api_port);
    pthread_mutex_unlock(&g_config_mutex);
    
    cJSON_AddItemToObject(json, "status", status);
    cJSON_AddItemToObject(json, "timestamp", timestamp);
    cJSON_AddItemToObject(json, "config", config);
    
    char *json_str = cJSON_Print(json);
    enum MHD_Result result = send_json_response(connection, json_str, MHD_HTTP_OK);
    
    free(json_str);
    cJSON_Delete(json);
    
    return result;
}

// Handle /samples endpoint
static enum MHD_Result handle_samples(struct MHD_Connection *connection, const char *url) {
    // Parse query parameters
    const char *limit_str = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "limit");
    int limit = limit_str ? atoi(limit_str) : 100;
    
    if (limit > 1000) limit = 1000; // Cap at 1000
    if (limit < 1) limit = 1;
    
    audio_sample_t *samples;
    pthread_mutex_lock(&g_db_mutex);
    int count = get_recent_samples(&samples, limit);
    pthread_mutex_unlock(&g_db_mutex);
    
    if (count < 0) {
        return send_json_response(connection, "{\"error\":\"Database error\"}", MHD_HTTP_INTERNAL_SERVER_ERROR);
    }
    
    cJSON *json = cJSON_CreateObject();
    cJSON *array = cJSON_CreateArray();
    
    for (int i = 0; i < count; i++) {
        cJSON *sample = cJSON_CreateObject();
        cJSON_AddNumberToObject(sample, "timestamp", samples[i].timestamp);
        cJSON_AddNumberToObject(sample, "rms", samples[i].rms);
        cJSON_AddNumberToObject(sample, "db", samples[i].db);
        cJSON_AddNumberToObject(sample, "peak", samples[i].peak);
        cJSON_AddItemToArray(array, sample);
    }
    
    cJSON_AddItemToObject(json, "samples", array);
    cJSON_AddNumberToObject(json, "count", count);
    
    char *json_str = cJSON_Print(json);
    enum MHD_Result result = send_json_response(connection, json_str, MHD_HTTP_OK);
    
    free(json_str);
    cJSON_Delete(json);
    if (samples) free(samples);
    
    return result;
}

// Handle /events endpoint
static enum MHD_Result handle_events(struct MHD_Connection *connection) {
    const char *limit_str = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "limit");
    int limit = limit_str ? atoi(limit_str) : 50;
    
    if (limit > 500) limit = 500;
    if (limit < 1) limit = 1;
    
    noise_event_t *events;
    pthread_mutex_lock(&g_db_mutex);
    int count = get_recent_events(&events, limit);
    pthread_mutex_unlock(&g_db_mutex);
    
    if (count < 0) {
        return send_json_response(connection, "{\"error\":\"Database error\"}", MHD_HTTP_INTERNAL_SERVER_ERROR);
    }
    
    cJSON *json = cJSON_CreateObject();
    cJSON *array = cJSON_CreateArray();
    
    for (int i = 0; i < count; i++) {
        cJSON *event = cJSON_CreateObject();
        cJSON_AddNumberToObject(event, "id", events[i].id);
        cJSON_AddNumberToObject(event, "start_ts", events[i].start_ts);
        cJSON_AddNumberToObject(event, "end_ts", events[i].end_ts);
        cJSON_AddNumberToObject(event, "duration_ms", events[i].duration_ms);
        cJSON_AddNumberToObject(event, "max_db", events[i].max_db);
        cJSON_AddNumberToObject(event, "avg_db", events[i].avg_db);
        cJSON_AddBoolToObject(event, "notified", events[i].notified);
        cJSON_AddItemToArray(array, event);
    }
    
    cJSON_AddItemToObject(json, "events", array);
    cJSON_AddNumberToObject(json, "count", count);
    
    char *json_str = cJSON_Print(json);
    enum MHD_Result result = send_json_response(connection, json_str, MHD_HTTP_OK);
    
    free(json_str);
    cJSON_Delete(json);
    if (events) free(events);
    
    return result;
}

// Main request handler
static enum MHD_Result request_handler(void *cls,
                                      struct MHD_Connection *connection,
                                      const char *url,
                                      const char *method,
                                      const char *version,
                                      const char *upload_data,
                                      size_t *upload_data_size,
                                      void **con_cls) {
    
    (void)cls; (void)version; (void)upload_data; (void)upload_data_size; (void)con_cls;
    
    // Handle CORS preflight
    if (strcmp(method, "OPTIONS") == 0) {
        struct MHD_Response *response = MHD_create_response_from_buffer(0, "", MHD_RESPMEM_PERSISTENT);
        MHD_add_response_header(response, "Access-Control-Allow-Origin", "*");
        MHD_add_response_header(response, "Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        MHD_add_response_header(response, "Access-Control-Allow-Headers", "Content-Type");
        enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
        MHD_destroy_response(response);
        return ret;
    }
    
    if (strcmp(method, "GET") != 0) {
        return send_json_response(connection, "{\"error\":\"Method not allowed\"}", MHD_HTTP_METHOD_NOT_ALLOWED);
    }
    
    if (strcmp(url, "/status") == 0) {
        return handle_status(connection);
    } else if (strcmp(url, "/samples") == 0) {
        return handle_samples(connection, url);
    } else if (strcmp(url, "/events") == 0) {
        return handle_events(connection);
    } else {
        return send_json_response(connection, "{\"error\":\"Not found\"}", MHD_HTTP_NOT_FOUND);
    }
}

int start_rest_api() {
    pthread_mutex_lock(&g_config_mutex);
    int port = g_config.api_port;
    pthread_mutex_unlock(&g_config_mutex);
    
    daemon = MHD_start_daemon(MHD_USE_THREAD_PER_CONNECTION,
                             port,
                             NULL, NULL,
                             &request_handler, NULL,
                             MHD_OPTION_END);
    
    if (!daemon) {
        log_message("ERROR", "Failed to start REST API server on port %d", port);
        return -1;
    }
    
    log_message("INFO", "REST API server started on port %d", port);
    return 0;
}

void stop_rest_api() {
    if (daemon) {
        MHD_stop_daemon(daemon);
        daemon = NULL;
        log_message("INFO", "REST API server stopped");
    }
}
