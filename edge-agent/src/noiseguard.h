#ifndef NOISEGUARD_H
#define NOISEGUARD_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <portaudio.h>
#include <sqlite3.h>
#include <cjson/cJSON.h>
#include <microhttpd.h>

// Configuration structure
typedef struct {
    int sample_rate;
    int frames_per_buffer;
    double threshold_db;
    int min_event_duration_ms;
    int max_event_duration_ms;
    int data_retention_days;
    int api_port;
    int websocket_port;
    char db_path[256];
    char log_level[16];
    int enable_email_alerts;
    char email_smtp_server[128];
    int email_smtp_port;
    char email_username[128];
    char email_password[128];
    char email_to[256];
} noiseguard_config_t;

// Audio sample structure
typedef struct {
    time_t timestamp;
    double rms;
    double db;
    double peak;
} audio_sample_t;

// Event structure
typedef struct {
    int id;
    time_t start_ts;
    time_t end_ts;
    int duration_ms;
    double max_db;
    double avg_db;
    int notified;
} noise_event_t;

// Global variables
extern noiseguard_config_t g_config;
extern sqlite3 *g_db;
extern volatile int g_running;
extern pthread_mutex_t g_config_mutex;
extern pthread_mutex_t g_db_mutex;

// Function declarations
int init_audio();
int start_audio_capture();
void stop_audio_capture();
void cleanup_audio();

int init_database();
int insert_sample(const audio_sample_t *sample);
int insert_event(const noise_event_t *event);
int get_recent_samples(audio_sample_t **samples, int count);
int get_recent_events(noise_event_t **events, int count);
void cleanup_database();

int load_config(const char *config_path);
int reload_config();
void cleanup_config();

int start_rest_api();
void stop_rest_api();

int start_websocket_server();
void stop_websocket_server();

void log_message(const char *level, const char *format, ...);
double rms_to_db(double rms);
time_t get_timestamp();
void signal_handler(int signum);

#endif // NOISEGUARD_H
