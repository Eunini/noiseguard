#!/bin/bash

# NoiseGuard Raspberry Pi Deployment Script

set -e

echo "🔊 NoiseGuard Raspberry Pi Setup"
echo "================================="

# Check if running as root
if [[ $EUID -eq 0 ]]; then
   echo "❌ This script should not be run as root (for security reasons)"
   exit 1
fi

# Update system
echo "📦 Updating system packages..."
sudo apt-get update
sudo apt-get upgrade -y

# Install required packages
echo "📦 Installing dependencies..."
sudo apt-get install -y \
    build-essential \
    cmake \
    pkg-config \
    git \
    curl \
    wget \
    python3 \
    python3-pip \
    python3-venv \
    libportaudio2 \
    libportaudio-ocaml-dev \
    libsqlite3-dev \
    libcjson-dev \
    libmicrohttpd-dev \
    libasound2-dev \
    alsa-utils \
    docker.io \
    docker-compose \
    nodejs \
    npm

# Add user to required groups
echo "👤 Adding user to audio and docker groups..."
sudo usermod -a -G audio,docker $USER

# Create directories
echo "📁 Creating directories..."
sudo mkdir -p /var/lib/noiseguard
sudo mkdir -p /var/log/noiseguard
sudo mkdir -p /etc/noiseguard
sudo chown $USER:$USER /var/lib/noiseguard /var/log/noiseguard

# Build edge agent
echo "🔨 Building edge agent..."
cd edge-agent
chmod +x build.sh
./build.sh

# Install edge agent as systemd service
echo "⚙️  Installing edge agent service..."
sudo ./scripts/install-service.sh

# Setup Python virtual environment for reporter and alerts
echo "🐍 Setting up Python environment..."
cd ../reporter
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
deactivate

cd ../alert-service
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
deactivate

# Install Node.js dependencies for dashboard
echo "📦 Installing Node.js dependencies..."
cd ../dashboard/backend
npm install --production

cd ../frontend
npm install
npm run build

# Create systemd services for Python components
echo "⚙️  Creating systemd services..."

# Reporter service (daily)
sudo tee /etc/systemd/system/noiseguard-reporter.service > /dev/null <<EOF
[Unit]
Description=NoiseGuard Daily Reporter
After=noiseguard.service

[Service]
Type=oneshot
User=$USER
WorkingDirectory=$(pwd)/../reporter
ExecStart=$(pwd)/../reporter/venv/bin/python reporter.py --days 1
StandardOutput=append:/var/log/noiseguard/reporter.log
StandardError=append:/var/log/noiseguard/reporter.log
EOF

# Reporter timer (daily at 6 AM)
sudo tee /etc/systemd/system/noiseguard-reporter.timer > /dev/null <<EOF
[Unit]
Description=Run NoiseGuard Reporter Daily
Requires=noiseguard-reporter.service

[Timer]
OnCalendar=06:00
Persistent=true

[Install]
WantedBy=timers.target
EOF

# Alert service
sudo tee /etc/systemd/system/noiseguard-alerts.service > /dev/null <<EOF
[Unit]
Description=NoiseGuard Alert Service
After=noiseguard.service
Requires=noiseguard.service

[Service]
Type=simple
User=$USER
WorkingDirectory=$(pwd)/../alert-service
ExecStart=$(pwd)/../alert-service/venv/bin/python alert_service.py --daemon
Restart=always
RestartSec=5
StandardOutput=append:/var/log/noiseguard/alerts.log
StandardError=append:/var/log/noiseguard/alerts.log

[Install]
WantedBy=multi-user.target
EOF

# Dashboard backend service
sudo tee /etc/systemd/system/noiseguard-dashboard.service > /dev/null <<EOF
[Unit]
Description=NoiseGuard Dashboard Backend
After=noiseguard.service
Requires=noiseguard.service

[Service]
Type=simple
User=$USER
WorkingDirectory=$(pwd)/../dashboard/backend
ExecStart=/usr/bin/node server.js
Restart=always
RestartSec=5
Environment=NODE_ENV=production
Environment=PORT=3001
Environment=WS_PORT=3002
Environment=DB_PATH=/var/lib/noiseguard/noiseguard.db
StandardOutput=append:/var/log/noiseguard/dashboard.log
StandardError=append:/var/log/noiseguard/dashboard.log

[Install]
WantedBy=multi-user.target
EOF

# Enable and start services
echo "🚀 Enabling and starting services..."
sudo systemctl daemon-reload

# Start core services
sudo systemctl enable noiseguard.service
sudo systemctl start noiseguard.service

# Start additional services
sudo systemctl enable noiseguard-alerts.service
sudo systemctl start noiseguard-alerts.service

sudo systemctl enable noiseguard-dashboard.service
sudo systemctl start noiseguard-dashboard.service

# Enable reporter timer
sudo systemctl enable noiseguard-reporter.timer
sudo systemctl start noiseguard-reporter.timer

# Setup nginx for frontend (optional)
if command -v nginx >/dev/null 2>&1; then
    echo "🌐 Setting up nginx for frontend..."
    sudo cp deployment/nginx.conf /etc/nginx/sites-available/noiseguard
    sudo ln -sf /etc/nginx/sites-available/noiseguard /etc/nginx/sites-enabled/default
    sudo systemctl restart nginx
else
    echo "⚠️  nginx not installed, frontend will be served by Node.js"
fi

# Optimize for Raspberry Pi
echo "⚡ Applying Raspberry Pi optimizations..."

# GPU memory split (more for CPU)
echo "gpu_mem=16" | sudo tee -a /boot/config.txt

# Disable unnecessary services
sudo systemctl disable bluetooth.service
sudo systemctl disable hciuart.service

# Setup log rotation
sudo tee /etc/logrotate.d/noiseguard > /dev/null <<EOF
/var/log/noiseguard/*.log {
    daily
    rotate 7
    compress
    delaycompress
    missingok
    notifempty
    create 644 $USER $USER
}
EOF

# Set resource limits
echo "Setting resource limits for optimal performance..."
sudo tee -a /etc/security/limits.conf <<EOF
$USER soft memlock 20480
$USER hard memlock 20480
$USER soft rtprio 10
$USER hard rtprio 10
EOF

# Create monitoring script
echo "📊 Creating monitoring script..."
tee ~/noiseguard-status.sh > /dev/null <<'EOF'
#!/bin/bash
echo "NoiseGuard System Status"
echo "======================="
echo
echo "Services:"
sudo systemctl status noiseguard.service --no-pager -l
echo
sudo systemctl status noiseguard-alerts.service --no-pager -l
echo
sudo systemctl status noiseguard-dashboard.service --no-pager -l
echo
echo "Recent logs:"
sudo journalctl -u noiseguard.service --since "1 hour ago" --no-pager | tail -5
echo
echo "Disk usage:"
df -h /var/lib/noiseguard
echo
echo "Memory usage:"
free -h
echo
echo "CPU usage:"
top -bn1 | grep "Cpu(s)" | awk '{print $2 $3}'
EOF

chmod +x ~/noiseguard-status.sh

echo "✅ NoiseGuard installation completed!"
echo
echo "🔧 Configuration:"
echo "  - Edge agent config: /etc/noiseguard/noiseguard.json"
echo "  - Database: /var/lib/noiseguard/noiseguard.db"
echo "  - Logs: /var/log/noiseguard/"
echo
echo "🌐 Access:"
echo "  - Dashboard: http://$(hostname -I | awk '{print $1}'):3001"
echo "  - API: http://$(hostname -I | awk '{print $1}'):8080"
echo
echo "📊 Commands:"
echo "  - Check status: ~/noiseguard-status.sh"
echo "  - View logs: sudo journalctl -u noiseguard.service -f"
echo "  - Stop services: sudo systemctl stop noiseguard*"
echo "  - Start services: sudo systemctl start noiseguard*"
echo
echo "⚠️  Please reboot your Raspberry Pi to apply all changes:"
echo "   sudo reboot"
