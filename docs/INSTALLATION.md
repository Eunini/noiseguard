# NoiseGuard Installation Guide

This guide provides detailed installation instructions for different deployment scenarios.

## 📋 Prerequisites

### Hardware Requirements

#### Minimum (Raspberry Pi 3B+)
- ARM Cortex-A53 1.4GHz quad-core
- 1GB RAM
- 16GB SD card (Class 10)
- USB microphone or audio HAT

#### Recommended (Raspberry Pi 4B)
- ARM Cortex-A72 1.5GHz quad-core
- 4GB RAM
- 32GB SD card (Class 10)
- Quality USB microphone or I2S audio HAT

#### Desktop/Server
- x86_64 processor
- 2GB RAM minimum
- Audio input device
- Linux/macOS/Windows

### Software Requirements

#### Operating System
- **Raspberry Pi**: Raspberry Pi OS (32-bit or 64-bit)
- **Desktop**: Ubuntu 20.04+, Debian 11+, macOS 10.15+, Windows 10+
- **Docker**: Any system supporting Docker

#### Dependencies
- **Build Tools**: GCC, CMake, Make
- **Audio**: PortAudio, ALSA (Linux)
- **Database**: SQLite3
- **Web**: libmicrohttpd, cJSON
- **Python**: Python 3.8+
- **Node.js**: Node.js 16+

## 🚀 Installation Methods

### Method 1: Automated Raspberry Pi Setup (Recommended)

This is the easiest way to get NoiseGuard running on a Raspberry Pi.

1. **Prepare Raspberry Pi**:
   ```bash
   # Update system
   sudo apt update && sudo apt upgrade -y
   
   # Enable SSH (optional)
   sudo systemctl enable ssh
   sudo systemctl start ssh
   ```

2. **Download and run setup script**:
   ```bash
   curl -sSL https://raw.githubusercontent.com/your-repo/noiseguard/main/deployment/setup-raspberry-pi.sh | bash
   ```

3. **Reboot**:
   ```bash
   sudo reboot
   ```

4. **Verify installation**:
   ```bash
   ~/noiseguard-status.sh
   ```

### Method 2: Manual Installation

#### Step 1: Install System Dependencies

**Ubuntu/Debian:**
```bash
sudo apt update
sudo apt install -y \
    build-essential cmake pkg-config git \
    libportaudio2 libportaudio-ocaml-dev \
    libsqlite3-dev libcjson-dev libmicrohttpd-dev \
    libasound2-dev python3 python3-pip python3-venv \
    nodejs npm
```

**CentOS/RHEL:**
```bash
sudo yum groupinstall -y "Development Tools"
sudo yum install -y cmake pkg-config git \
    portaudio-devel sqlite-devel libcjson-devel \
    libmicrohttpd-devel alsa-lib-devel \
    python3 python3-pip nodejs npm
```

**macOS (with Homebrew):**
```bash
brew install cmake pkg-config portaudio sqlite3 cjson libmicrohttpd node python3
```

#### Step 2: Build Edge Agent

```bash
cd edge-agent
mkdir build && cd build
cmake ..
make -j$(nproc)

# Test the build
./noiseguard --help
```

#### Step 3: Install Edge Agent

```bash
# Create directories
sudo mkdir -p /etc/noiseguard /var/lib/noiseguard /var/log/noiseguard

# Copy configuration
sudo cp ../config/noiseguard.json /etc/noiseguard/

# Install binary
sudo cp noiseguard /usr/local/bin/

# Create user
sudo useradd -r -s /bin/false -d /var/lib/noiseguard noiseguard
sudo usermod -a -G audio noiseguard
sudo chown noiseguard:noiseguard /var/lib/noiseguard /var/log/noiseguard
```

#### Step 4: Create Systemd Service

```bash
sudo tee /etc/systemd/system/noiseguard.service > /dev/null <<EOF
[Unit]
Description=NoiseGuard Real-time Noise Monitoring
After=network.target sound.target

[Service]
Type=simple
User=noiseguard
Group=audio
ExecStart=/usr/local/bin/noiseguard /etc/noiseguard/noiseguard.json
Restart=always
RestartSec=5
StandardOutput=append:/var/log/noiseguard/noiseguard.log
StandardError=append:/var/log/noiseguard/noiseguard.log

# Security settings
NoNewPrivileges=true
ProtectSystem=strict
ProtectHome=true
ReadWritePaths=/var/lib/noiseguard /var/log/noiseguard
PrivateTmp=true

# Resource limits
MemoryMax=20M
CPUQuota=5%

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl daemon-reload
sudo systemctl enable noiseguard.service
sudo systemctl start noiseguard.service
```

#### Step 5: Setup Dashboard Backend

```bash
cd dashboard/backend
npm install --production

# Create service
sudo tee /etc/systemd/system/noiseguard-dashboard.service > /dev/null <<EOF
[Unit]
Description=NoiseGuard Dashboard Backend
After=noiseguard.service

[Service]
Type=simple
User=$USER
WorkingDirectory=$(pwd)
ExecStart=/usr/bin/node server.js
Restart=always
RestartSec=5
Environment=NODE_ENV=production
Environment=PORT=3001
Environment=DB_PATH=/var/lib/noiseguard/noiseguard.db

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl enable noiseguard-dashboard.service
sudo systemctl start noiseguard-dashboard.service
```

#### Step 6: Setup Dashboard Frontend

```bash
cd dashboard/frontend
npm install
npm run build

# Serve with nginx or static server
# For development:
npm start
```

#### Step 7: Setup Reporter

```bash
cd reporter
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt

# Test reporter
python reporter.py --days 1

# Create daily cron job
echo "0 6 * * * cd $(pwd) && ./venv/bin/python reporter.py --days 1" | crontab -
```

#### Step 8: Setup Alert Service

```bash
cd alert-service
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt

# Configure alerts
cp alert_config.json alert_config.json.backup
# Edit alert_config.json with your settings

# Test alerts
python alert_service.py --test

# Create service
sudo tee /etc/systemd/system/noiseguard-alerts.service > /dev/null <<EOF
[Unit]
Description=NoiseGuard Alert Service
After=noiseguard.service

[Service]
Type=simple
User=$USER
WorkingDirectory=$(pwd)
ExecStart=$(pwd)/venv/bin/python alert_service.py --daemon
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl enable noiseguard-alerts.service
sudo systemctl start noiseguard-alerts.service
```

### Method 3: Docker Installation

#### Step 1: Install Docker

**Ubuntu/Debian:**
```bash
curl -fsSL https://get.docker.com -o get-docker.sh
sudo sh get-docker.sh
sudo usermod -aG docker $USER
```

#### Step 2: Deploy with Docker Compose

```bash
cd deployment

# Create data directory
sudo mkdir -p /var/lib/noiseguard
sudo chown $USER:$USER /var/lib/noiseguard

# Start services
docker-compose up -d

# Check status
docker-compose ps
docker-compose logs -f
```

**Note**: The edge agent should still run on the host for audio access:

```bash
# Build and run edge agent separately
cd edge-agent
./build.sh
sudo ./scripts/install-service.sh
```

## 🔧 Configuration

### Audio Configuration

#### Raspberry Pi Audio Setup

1. **Enable audio**:
   ```bash
   # Add to /boot/config.txt
   dtparam=audio=on
   
   # For USB audio
   # Add to /boot/config.txt
   dtoverlay=snd-usb-audio
   ```

2. **Configure ALSA**:
   ```bash
   # List audio devices
   arecord -l
   
   # Test recording
   arecord -f cd -t wav -d 5 test.wav
   aplay test.wav
   ```

3. **Set default audio device**:
   ```bash
   # Create ~/.asoundrc
   tee ~/.asoundrc > /dev/null <<EOF
   pcm.!default {
       type hw
       card 1  # Your audio device card number
   }
   ctl.!default {
       type hw
       card 1
   }
   EOF
   ```

#### USB Microphone Setup

1. **Check USB devices**:
   ```bash
   lsusb
   dmesg | grep -i audio
   ```

2. **Configure permissions**:
   ```bash
   sudo usermod -a -G audio noiseguard
   ```

### Firewall Configuration

```bash
# UFW (Ubuntu/Debian)
sudo ufw allow 8080/tcp  # Edge agent API
sudo ufw allow 8081/tcp  # Edge agent WebSocket
sudo ufw allow 3001/tcp  # Dashboard backend
sudo ufw allow 80/tcp    # Frontend (if using nginx)

# iptables
sudo iptables -A INPUT -p tcp --dport 8080 -j ACCEPT
sudo iptables -A INPUT -p tcp --dport 8081 -j ACCEPT
sudo iptables -A INPUT -p tcp --dport 3001 -j ACCEPT
```

### Performance Tuning

#### Raspberry Pi Optimizations

1. **GPU memory split**:
   ```bash
   # Add to /boot/config.txt
   gpu_mem=16
   ```

2. **CPU governor**:
   ```bash
   echo 'performance' | sudo tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor
   ```

3. **Disable unnecessary services**:
   ```bash
   sudo systemctl disable bluetooth.service
   sudo systemctl disable hciuart.service
   sudo systemctl disable triggerhappy.service
   ```

4. **Optimize SD card**:
   ```bash
   # Add to /boot/cmdline.txt
   # fsck.repair=yes
   
   # Mount with noatime
   # Add to /etc/fstab
   # /dev/mmcblk0p2 / ext4 defaults,noatime 0 1
   ```

## 🧪 Testing Installation

### Basic Functionality Test

```bash
# Check services
sudo systemctl status noiseguard.service
curl http://localhost:8080/status

# Check dashboard
curl http://localhost:3001/api/status

# Check database
sqlite3 /var/lib/noiseguard/noiseguard.db "SELECT COUNT(*) FROM samples;"

# Test alerts
cd alert-service
python alert_service.py --test

# Generate test report
cd reporter
python reporter.py --days 1
```

### Audio Test

```bash
# Record test sample
arecord -f cd -t wav -d 10 /tmp/test.wav

# Check if edge agent is receiving audio
tail -f /var/log/noiseguard/noiseguard.log

# Generate noise and check event detection
# Make some noise and check:
curl http://localhost:8080/events | jq .
```

### Load Test

```bash
# Monitor resource usage during operation
htop
iostat 1

# Check memory usage
cat /proc/meminfo | grep -E 'MemTotal|MemFree|MemAvailable'

# Monitor database growth
watch -n 60 'du -h /var/lib/noiseguard/noiseguard.db'
```

## 🔍 Troubleshooting

### Common Issues

1. **Audio device not found**:
   ```bash
   # Check audio devices
   arecord -l
   cat /proc/asound/cards
   
   # Check permissions
   groups noiseguard
   ls -la /dev/snd/
   ```

2. **Service won't start**:
   ```bash
   # Check logs
   sudo journalctl -u noiseguard.service -f
   
   # Test manually
   sudo -u noiseguard /usr/local/bin/noiseguard /etc/noiseguard/noiseguard.json
   ```

3. **High CPU usage**:
   ```bash
   # Check configuration
   cat /etc/noiseguard/noiseguard.json
   
   # Try reducing sample rate or increasing buffer size
   # Edit threshold_db to reduce event processing
   ```

4. **Database errors**:
   ```bash
   # Check database integrity
   sqlite3 /var/lib/noiseguard/noiseguard.db "PRAGMA integrity_check;"
   
   # Check permissions
   ls -la /var/lib/noiseguard/
   ```

5. **Dashboard not accessible**:
   ```bash
   # Check if backend is running
   curl http://localhost:3001/health
   
   # Check firewall
   sudo ufw status
   netstat -tlnp | grep :3001
   ```

### Performance Issues

1. **Memory leaks**:
   ```bash
   # Monitor memory usage
   while true; do
     ps aux | grep noiseguard | grep -v grep
     sleep 60
   done
   ```

2. **Database performance**:
   ```bash
   # Analyze database
   sqlite3 /var/lib/noiseguard/noiseguard.db ".schema"
   sqlite3 /var/lib/noiseguard/noiseguard.db "EXPLAIN QUERY PLAN SELECT * FROM samples ORDER BY timestamp DESC LIMIT 100;"
   ```

### Recovery Procedures

1. **Reset configuration**:
   ```bash
   sudo cp edge-agent/config/noiseguard.json /etc/noiseguard/
   sudo systemctl restart noiseguard.service
   ```

2. **Clean database**:
   ```bash
   sudo systemctl stop noiseguard.service
   sudo -u noiseguard sqlite3 /var/lib/noiseguard/noiseguard.db "DELETE FROM samples; DELETE FROM events; VACUUM;"
   sudo systemctl start noiseguard.service
   ```

3. **Complete reinstall**:
   ```bash
   sudo systemctl stop noiseguard*
   sudo rm -rf /var/lib/noiseguard/* /var/log/noiseguard/*
   # Re-run installation steps
   ```

## 📚 Next Steps

After successful installation:

1. **Configure thresholds** based on your environment
2. **Set up email alerts** for notifications
3. **Schedule regular reports** 
4. **Monitor system performance**
5. **Set up backup procedures** for database
6. **Consider redundancy** for critical applications

For detailed configuration options, see the main README.md file.
