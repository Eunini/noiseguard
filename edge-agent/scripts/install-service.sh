#!/bin/bash

# Install NoiseGuard as systemd service

set -e

if [ "$EUID" -ne 0 ]; then
    echo "Please run as root (use sudo)"
    exit 1
fi

# Create directories
mkdir -p /etc/noiseguard
mkdir -p /var/lib/noiseguard
mkdir -p /var/log/noiseguard

# Copy configuration
cp ../config/noiseguard.json /etc/noiseguard/

# Create user
if ! id "noiseguard" &>/dev/null; then
    useradd -r -s /bin/false -d /var/lib/noiseguard noiseguard
fi

# Set permissions
chown noiseguard:noiseguard /var/lib/noiseguard
chown noiseguard:noiseguard /var/log/noiseguard
chmod 755 /var/lib/noiseguard
chmod 755 /var/log/noiseguard

# Install binary
cp ../build/noiseguard /usr/local/bin/
chmod 755 /usr/local/bin/noiseguard

# Create systemd service file
cat > /etc/systemd/system/noiseguard.service << EOF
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
ProtectKernelTunables=true
ProtectKernelModules=true
ProtectControlGroups=true

# Resource limits (optimized for Raspberry Pi)
MemoryMax=20M
CPUQuota=5%

[Install]
WantedBy=multi-user.target
EOF

# Enable and start service
systemctl daemon-reload
systemctl enable noiseguard.service

echo "NoiseGuard service installed successfully!"
echo ""
echo "Commands:"
echo "  Start:   sudo systemctl start noiseguard"
echo "  Stop:    sudo systemctl stop noiseguard"
echo "  Status:  sudo systemctl status noiseguard"
echo "  Logs:    sudo journalctl -u noiseguard -f"
echo ""
echo "Configuration: /etc/noiseguard/noiseguard.json"
echo "Database:      /var/lib/noiseguard/noiseguard.db"
echo "Logs:          /var/log/noiseguard/noiseguard.log"
