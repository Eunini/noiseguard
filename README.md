# NoiseGuard - Real-time Noise Monitoring System

NoiseGuard is a comprehensive real-time noise monitoring system designed for edge devices like Raspberry Pi. It provides continuous audio monitoring, event detection, alerting, and reporting capabilities with a modern web dashboard.

## 🎯 Features

### Core Monitoring
- **Real-time Audio Capture**: Uses PortAudio for cross-platform audio capture
- **RMS to Decibel Conversion**: Accurate noise level measurement
- **Event Detection**: Configurable threshold-based noise event detection
- **SQLite Database**: Efficient local data storage with automatic cleanup

### Web Dashboard
- **Live Gauge**: Real-time noise level display
- **Historical Charts**: Interactive noise level timelines using Recharts
- **Event Management**: Browse and analyze noise events
- **Configuration UI**: Modify system settings through web interface
- **WebSocket Updates**: Real-time data streaming

### Alerting System
- **Email Alerts**: SMTP-based email notifications
- **SMS Alerts**: Twilio integration for SMS notifications
- **Push Notifications**: Pushover, Slack, and Discord support
- **Smart Deduplication**: Prevents alert spam
- **Quiet Hours**: Suppress alerts during specified times

### Reporting
- **Automated Reports**: Daily/weekly HTML and PDF reports
- **Charts & Analytics**: matplotlib-based visualizations
- **Email Delivery**: Automatic report distribution
- **Historical Analysis**: Trend analysis and statistics

### Performance Optimized
- **Low Resource Usage**: <5% CPU, <20MB RAM on Raspberry Pi
- **Efficient Data Storage**: Automatic data retention management
- **Systemd Integration**: Proper Linux service management
- **Hot Configuration**: Runtime configuration updates

## 🏗️ Architecture

```
┌─────────────────┐    ┌─────────────────┐    ┌─────────────────┐
│   Edge Agent    │    │    Dashboard    │    │ Alert Service   │
│      (C)        │    │ (React+Node.js) │    │    (Python)     │
├─────────────────┤    ├─────────────────┤    ├─────────────────┤
│ • Audio Capture │    │ • Web UI        │    │ • Email Alerts  │
│ • Event Detection│    │ • REST API      │    │ • SMS Alerts    │
│ • SQLite Storage│    │ • WebSocket     │    │ • Push Alerts   │
│ • REST API      │    │ • Configuration │    │ • Deduplication │
│ • WebSocket     │    │ • Real-time UI  │    │ • Quiet Hours   │
└─────────────────┘    └─────────────────┘    └─────────────────┘
         │                       │                       │
         └───────────────────────┼───────────────────────┘
                                 │
                    ┌─────────────────┐
                    │ Reporter Service│
                    │    (Python)     │
                    ├─────────────────┤
                    │ • Daily Reports │
                    │ • PDF/HTML Gen  │
                    │ • Email Reports │
                    │ • Charts        │
                    └─────────────────┘
```

## 🚀 Quick Start

### Raspberry Pi Setup (Recommended)

1. **Clone the repository**:
   ```bash
   git clone <repository-url>
   cd noiseguard
   ```

2. **Run the setup script**:
   ```bash
   chmod +x deployment/setup-raspberry-pi.sh
   ./deployment/setup-raspberry-pi.sh
   ```

3. **Reboot the device**:
   ```bash
   sudo reboot
   ```

4. **Access the dashboard**:
   - Open browser to `http://your-pi-ip:3001`
   - API available at `http://your-pi-ip:8080`

### Manual Installation

#### Edge Agent (C)
```bash
cd edge-agent
chmod +x build.sh
./build.sh

# Install as system service
sudo ./scripts/install-service.sh
```

#### Dashboard Backend (Node.js)
```bash
cd dashboard/backend
npm install
npm start
```

#### Dashboard Frontend (React)
```bash
cd dashboard/frontend
npm install
npm run build
npm start
```

#### Reporter (Python)
```bash
cd reporter
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
python reporter.py --days 1
```

#### Alert Service (Python)
```bash
cd alert-service
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
python alert_service.py --test  # Test configuration
python alert_service.py --daemon  # Run as service
```

### Docker Deployment

```bash
cd deployment
docker-compose up -d
```

Note: The edge agent should run directly on the host for audio access.

## ⚙️ Configuration

### Edge Agent Configuration

Edit `/etc/noiseguard/noiseguard.json`:

```json
{
  "sample_rate": 44100,
  "frames_per_buffer": 512,
  "threshold_db": 65.0,
  "min_event_duration_ms": 1000,
  "max_event_duration_ms": 300000,
  "data_retention_days": 30,
  "api_port": 8080,
  "websocket_port": 8081,
  "db_path": "/var/lib/noiseguard/noiseguard.db",
  "log_level": "INFO"
}
```

### Alert Configuration

Edit `alert-service/alert_config.json`:

```json
{
  "email": {
    "enabled": true,
    "smtp_server": "smtp.gmail.com",
    "smtp_port": 587,
    "username": "your-email@gmail.com",
    "password": "your-app-password",
    "to_addresses": ["admin@example.com"],
    "from_address": "noiseguard@example.com"
  },
  "thresholds": {
    "immediate_alert_db": 85,
    "sustained_alert_db": 75,
    "sustained_duration_seconds": 300
  },
  "quiet_hours": {
    "enabled": true,
    "start_hour": 22,
    "end_hour": 8
  }
}
```

### Reporter Configuration

Edit `reporter/config.json`:

```json
{
  "database_path": "/var/lib/noiseguard/noiseguard.db",
  "output_directory": "./reports",
  "email": {
    "enabled": true,
    "smtp_server": "smtp.gmail.com",
    "to_addresses": ["admin@example.com"]
  }
}
```

## 📊 API Reference

### REST API Endpoints

- `GET /status` - System status and statistics
- `GET /samples?limit=100&hours=24` - Recent audio samples
- `GET /events?limit=50&hours=24` - Recent noise events
- `GET /chart-data?hours=24&interval=hour` - Aggregated chart data
- `GET /config` - Current configuration
- `POST /config` - Update configuration
- `GET /statistics?hours=24` - Detailed statistics
- `GET /hourly-breakdown?hours=24` - Hourly breakdown

### WebSocket Events

- `sample_update` - Real-time audio sample data
- `config_update` - Configuration changes
- `event` - New noise event detected
- `status` - System status updates

## 🔧 Monitoring & Maintenance

### System Status
```bash
# Check all services
~/noiseguard-status.sh

# Individual service status
sudo systemctl status noiseguard.service
sudo systemctl status noiseguard-alerts.service
sudo systemctl status noiseguard-dashboard.service
```

### Logs
```bash
# Edge agent logs
sudo journalctl -u noiseguard.service -f

# Dashboard logs
sudo journalctl -u noiseguard-dashboard.service -f

# Alert service logs
sudo journalctl -u noiseguard-alerts.service -f

# All NoiseGuard logs
sudo journalctl -u "noiseguard*" -f
```

### Database Management
```bash
# Check database size
du -h /var/lib/noiseguard/noiseguard.db

# Manual cleanup (older than 30 days)
sqlite3 /var/lib/noiseguard/noiseguard.db "DELETE FROM samples WHERE timestamp < strftime('%s', 'now', '-30 days');"

# Vacuum database
sqlite3 /var/lib/noiseguard/noiseguard.db "VACUUM;"
```

## 🔒 Security Considerations

1. **Network Security**: Use HTTPS in production
2. **Database Access**: Restrict database file permissions
3. **API Authentication**: Consider adding API keys for production
4. **Email Credentials**: Use app passwords instead of account passwords
5. **System Updates**: Keep system and dependencies updated

## 🐛 Troubleshooting

### Audio Issues
```bash
# Check audio devices
arecord -l

# Test audio capture
arecord -f cd -t wav -d 5 test.wav

# Check ALSA configuration
cat /proc/asound/cards
```

### Service Issues
```bash
# Restart services
sudo systemctl restart noiseguard.service

# Check for errors
sudo systemctl status noiseguard.service
sudo journalctl -u noiseguard.service --since "10 minutes ago"
```

### Performance Issues
```bash
# Check resource usage
htop
iotop

# Monitor database performance
sudo lsof /var/lib/noiseguard/noiseguard.db
```

### Common Issues

1. **No audio input**: Check microphone permissions and ALSA configuration
2. **High CPU usage**: Reduce sample rate or increase buffer size
3. **Database locked**: Ensure only one process accesses database
4. **WebSocket not connecting**: Check firewall and port configuration
5. **Alerts not sending**: Verify SMTP settings and test connectivity

## 📈 Performance Tuning

### Raspberry Pi Optimizations

1. **GPU Memory Split**: Reduce GPU memory to 16MB
2. **Disable Bluetooth**: If not needed
3. **CPU Governor**: Set to 'performance' if needed
4. **SD Card**: Use high-quality, high-speed SD card
5. **Cooling**: Ensure adequate cooling for sustained performance

### Database Optimizations

1. **WAL Mode**: Enabled by default for better concurrency
2. **Regular Vacuum**: Automated cleanup prevents bloat
3. **Index Usage**: Database includes proper indexes
4. **Retention Policy**: Configure appropriate data retention

## 🤝 Contributing

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests if applicable
5. Submit a pull request

## 📄 License

MIT License - see LICENSE file for details.

## 🆘 Support

For support, please:
1. Check the troubleshooting section
2. Review the logs for error messages
3. Open an issue on GitHub with detailed information

---

**NoiseGuard** - Professional noise monitoring made simple.
