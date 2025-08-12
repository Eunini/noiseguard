#include "noiseguard.h"

static PaStream *stream = NULL;
static pthread_t capture_thread;
static volatile int capture_running = 0;

// Current event tracking
static noise_event_t current_event = {0};
static int event_active = 0;
static time_t event_start_time = 0;

// Audio callback function
static int audio_callback(const void *inputBuffer, void *outputBuffer,
                         unsigned long framesPerBuffer,
                         const PaStreamCallbackTimeInfo *timeInfo,
                         PaStreamCallbackFlags statusFlags,
                         void *userData) {
    
    const float *input = (const float *)inputBuffer;
    (void)outputBuffer; // Prevent unused variable warning
    (void)timeInfo;
    (void)statusFlags;
    (void)userData;
    
    if (input == NULL) return paContinue;
    
    // Calculate RMS
    double sum = 0.0;
    double peak = 0.0;
    
    for (unsigned long i = 0; i < framesPerBuffer; i++) {
        double sample = fabs(input[i]);
        sum += sample * sample;
        if (sample > peak) peak = sample;
    }
    
    double rms = sqrt(sum / framesPerBuffer);
    double db = rms_to_db(rms);
    
    // Create sample record
    audio_sample_t sample = {
        .timestamp = get_timestamp(),
        .rms = rms,
        .db = db,
        .peak = peak
    };
    
    // Insert sample into database
    pthread_mutex_lock(&g_db_mutex);
    insert_sample(&sample);
    pthread_mutex_unlock(&g_db_mutex);
    
    // Check for noise events
    pthread_mutex_lock(&g_config_mutex);
    double threshold = g_config.threshold_db;
    int min_duration = g_config.min_event_duration_ms;
    int max_duration = g_config.max_event_duration_ms;
    pthread_mutex_unlock(&g_config_mutex);
    
    if (db > threshold) {
        if (!event_active) {
            // Start new event
            event_active = 1;
            event_start_time = sample.timestamp;
            current_event.start_ts = sample.timestamp;
            current_event.max_db = db;
            current_event.avg_db = db;
            current_event.notified = 0;
        } else {
            // Update existing event
            if (db > current_event.max_db) {
                current_event.max_db = db;
            }
            // Update average (simple moving average)
            current_event.avg_db = (current_event.avg_db + db) / 2.0;
        }
    } else {
        if (event_active) {
            // End event
            current_event.end_ts = sample.timestamp;
            current_event.duration_ms = (int)((current_event.end_ts - current_event.start_ts) * 1000);
            
            // Only record if event meets minimum duration
            if (current_event.duration_ms >= min_duration && 
                current_event.duration_ms <= max_duration) {
                
                pthread_mutex_lock(&g_db_mutex);
                insert_event(&current_event);
                pthread_mutex_unlock(&g_db_mutex);
                
                log_message("INFO", "Noise event recorded: %.1f dB for %d ms", 
                           current_event.max_db, current_event.duration_ms);
            }
            
            event_active = 0;
            memset(&current_event, 0, sizeof(current_event));
        }
    }
    
    return paContinue;
}

int init_audio() {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        log_message("ERROR", "PortAudio initialization failed: %s", Pa_GetErrorText(err));
        return -1;
    }
    
    log_message("INFO", "PortAudio initialized successfully");
    return 0;
}

int start_audio_capture() {
    PaStreamParameters inputParameters;
    PaError err;
    
    // Get default input device
    inputParameters.device = Pa_GetDefaultInputDevice();
    if (inputParameters.device == paNoDevice) {
        log_message("ERROR", "No default input device found");
        return -1;
    }
    
    const PaDeviceInfo *deviceInfo = Pa_GetDeviceInfo(inputParameters.device);
    log_message("INFO", "Using input device: %s", deviceInfo->name);
    
    inputParameters.channelCount = 1; // Mono
    inputParameters.sampleFormat = paFloat32;
    inputParameters.suggestedLatency = deviceInfo->defaultLowInputLatency;
    inputParameters.hostApiSpecificStreamInfo = NULL;
    
    pthread_mutex_lock(&g_config_mutex);
    int sample_rate = g_config.sample_rate;
    int frames_per_buffer = g_config.frames_per_buffer;
    pthread_mutex_unlock(&g_config_mutex);
    
    err = Pa_OpenStream(&stream,
                        &inputParameters,
                        NULL, // No output
                        sample_rate,
                        frames_per_buffer,
                        paClipOff,
                        audio_callback,
                        NULL);
    
    if (err != paNoError) {
        log_message("ERROR", "Failed to open audio stream: %s", Pa_GetErrorText(err));
        return -1;
    }
    
    err = Pa_StartStream(stream);
    if (err != paNoError) {
        log_message("ERROR", "Failed to start audio stream: %s", Pa_GetErrorText(err));
        Pa_CloseStream(stream);
        return -1;
    }
    
    capture_running = 1;
    log_message("INFO", "Audio capture started (Sample rate: %d Hz, Buffer: %d frames)", 
               sample_rate, frames_per_buffer);
    
    return 0;
}

void stop_audio_capture() {
    if (stream && capture_running) {
        capture_running = 0;
        
        PaError err = Pa_StopStream(stream);
        if (err != paNoError) {
            log_message("WARNING", "Error stopping audio stream: %s", Pa_GetErrorText(err));
        }
        
        err = Pa_CloseStream(stream);
        if (err != paNoError) {
            log_message("WARNING", "Error closing audio stream: %s", Pa_GetErrorText(err));
        }
        
        stream = NULL;
        log_message("INFO", "Audio capture stopped");
    }
}

void cleanup_audio() {
    stop_audio_capture();
    Pa_Terminate();
    log_message("INFO", "PortAudio terminated");
}
