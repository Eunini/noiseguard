#!/bin/bash

# Setup and run NoiseGuard Reporter

set -e

echo "Setting up NoiseGuard Reporter..."

# Create virtual environment if it doesn't exist
if [ ! -d "venv" ]; then
    echo "Creating virtual environment..."
    python3 -m venv venv
fi

# Activate virtual environment
source venv/bin/activate

# Install dependencies
echo "Installing dependencies..."
pip install -r requirements.txt

echo "Setup complete!"
echo ""
echo "Usage examples:"
echo "  Daily report:   ./venv/bin/python reporter.py --days 1"
echo "  Weekly report:  ./venv/bin/python reporter.py --days 7"
echo "  PDF only:       ./venv/bin/python reporter.py --days 1 --format pdf"
echo ""
echo "Edit config.json to configure database path and email settings."
