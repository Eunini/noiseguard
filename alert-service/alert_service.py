#!/usr/bin/env python3
"""
NoiseGuard Alert Service - Handle email/SMS/push notifications
"""

import sqlite3
import smtplib
import json
import time
import logging
import argparse
from datetime import datetime, timedelta
from email.mime.text import MIMEText
from email.mime.multipart import MIMEMultipart
from threading import Thread, Event
import requests
from typing import Dict, List, Optional

class AlertService:
    def __init__(self, config_path='alert_config.json'):
        self.config = self.load_config(config_path)
        self.setup_logging()
        self.stop_event = Event()
        self.last_alert_times = {}  # For deduplication
        
    def load_config(self, config_path):
        """Load configuration from JSON file"""
        default_config = {
            "database_path": "/var/lib/noiseguard/noiseguard.db",
            "check_interval": 30,  # seconds
            "email": {
                "enabled": False,
                "smtp_server": "smtp.gmail.com",
                "smtp_port": 587,
                "username": "",
                "password": "",
                "to_addresses": [],
                "from_address": ""
            },
            "sms": {
                "enabled": False,
                "provider": "twilio",  # twilio, nexmo, etc.
                "account_sid": "",
                "auth_token": "",
                "from_number": "",
                "to_numbers": []
            },
            "push": {
                "enabled": False,
                "service": "pushover",  # pushover, slack, discord
                "api_key": "",
                "user_key": "",
                "webhook_url": ""
            },
            "thresholds": {
                "immediate_alert_db": 85,
                "sustained_alert_db": 75,
                "sustained_duration_seconds": 300
            },
            "deduplication": {
                "min_interval_seconds": 900,  # 15 minutes
                "enable": True
            },
            "quiet_hours": {
                "enabled": False,
                "start_hour": 22,  # 10 PM
                "end_hour": 8     # 8 AM
            }
        }
        
        try:
            with open(config_path, 'r') as f:
                user_config = json.load(f)
                default_config.update(user_config)
        except FileNotFoundError:
            self.logger.warning(f"Config file {config_path} not found, using defaults")
        except json.JSONDecodeError as e:
            self.logger.error(f"Invalid JSON in config file: {e}")
            
        return default_config
    
    def setup_logging(self):
        """Setup logging configuration"""
        logging.basicConfig(
            level=logging.INFO,
            format='%(asctime)s - %(levelname)s - %(message)s',
            handlers=[
                logging.FileHandler('alert_service.log'),
                logging.StreamHandler()
            ]
        )
        self.logger = logging.getLogger(__name__)
    
    def connect_database(self):
        """Connect to SQLite database"""
        try:
            conn = sqlite3.connect(self.config['database_path'])
            conn.row_factory = sqlite3.Row
            return conn
        except sqlite3.Error as e:
            self.logger.error(f"Database connection failed: {e}")
            raise
    
    def is_quiet_hours(self):
        """Check if current time is within quiet hours"""
        if not self.config['quiet_hours']['enabled']:
            return False
            
        now = datetime.now()
        start_hour = self.config['quiet_hours']['start_hour']
        end_hour = self.config['quiet_hours']['end_hour']
        
        if start_hour > end_hour:  # Crosses midnight
            return now.hour >= start_hour or now.hour < end_hour
        else:
            return start_hour <= now.hour < end_hour
    
    def should_send_alert(self, alert_type: str, event_data: Dict) -> bool:
        """Check if alert should be sent based on deduplication rules"""
        if not self.config['deduplication']['enable']:
            return True
            
        if self.is_quiet_hours():
            self.logger.info("Suppressing alert due to quiet hours")
            return False
            
        alert_key = f"{alert_type}_{event_data.get('max_db', 0):.0f}"
        now = datetime.now()
        
        if alert_key in self.last_alert_times:
            time_diff = (now - self.last_alert_times[alert_key]).total_seconds()
            if time_diff < self.config['deduplication']['min_interval_seconds']:
                self.logger.info(f"Suppressing duplicate alert {alert_key} (last sent {time_diff:.0f}s ago)")
                return False
        
        self.last_alert_times[alert_key] = now
        return True
    
    def send_email_alert(self, subject: str, body: str, event_data: Dict = None):
        """Send email alert"""
        if not self.config['email']['enabled']:
            return
            
        try:
            msg = MIMEMultipart()
            msg['From'] = self.config['email']['from_address']
            msg['To'] = ', '.join(self.config['email']['to_addresses'])
            msg['Subject'] = subject
            
            # Add HTML formatting
            html_body = f"""
            <html>
                <body>
                    <h2>NoiseGuard Alert</h2>
                    <p>{body}</p>
                    
                    {f'''
                    <h3>Event Details:</h3>
                    <ul>
                        <li><strong>Start Time:</strong> {datetime.fromtimestamp(event_data['start_ts']).strftime('%Y-%m-%d %H:%M:%S') if event_data and 'start_ts' in event_data else 'N/A'}</li>
                        <li><strong>Duration:</strong> {event_data['duration_ms'] / 1000:.1f} seconds</li>
                        <li><strong>Maximum Level:</strong> {event_data['max_db']:.1f} dB</li>
                        <li><strong>Average Level:</strong> {event_data['avg_db']:.1f} dB</li>
                    </ul>
                    ''' if event_data else ''}
                    
                    <p><em>This alert was generated by NoiseGuard monitoring system.</em></p>
                </body>
            </html>
            """
            
            msg.attach(MIMEText(html_body, 'html'))
            
            server = smtplib.SMTP(self.config['email']['smtp_server'], self.config['email']['smtp_port'])
            server.starttls()
            server.login(self.config['email']['username'], self.config['email']['password'])
            
            text = msg.as_string()
            server.sendmail(
                self.config['email']['from_address'], 
                self.config['email']['to_addresses'], 
                text
            )
            server.quit()
            
            self.logger.info(f"Email alert sent: {subject}")
            
        except Exception as e:
            self.logger.error(f"Failed to send email alert: {e}")
    
    def send_sms_alert(self, message: str, event_data: Dict = None):
        """Send SMS alert via Twilio"""
        if not self.config['sms']['enabled']:
            return
            
        try:
            from twilio.rest import Client
            
            client = Client(
                self.config['sms']['account_sid'], 
                self.config['sms']['auth_token']
            )
            
            full_message = f"NoiseGuard Alert: {message}"
            if event_data:
                full_message += f" Level: {event_data['max_db']:.1f}dB at {datetime.fromtimestamp(event_data['start_ts']).strftime('%H:%M')}"
            
            for number in self.config['sms']['to_numbers']:
                client.messages.create(
                    body=full_message,
                    from_=self.config['sms']['from_number'],
                    to=number
                )
            
            self.logger.info(f"SMS alert sent to {len(self.config['sms']['to_numbers'])} recipients")
            
        except ImportError:
            self.logger.error("Twilio library not installed. Install with: pip install twilio")
        except Exception as e:
            self.logger.error(f"Failed to send SMS alert: {e}")
    
    def send_push_notification(self, title: str, message: str, event_data: Dict = None):
        """Send push notification"""
        if not self.config['push']['enabled']:
            return
            
        service = self.config['push']['service'].lower()
        
        try:
            if service == 'pushover':
                self._send_pushover(title, message, event_data)
            elif service == 'slack':
                self._send_slack(title, message, event_data)
            elif service == 'discord':
                self._send_discord(title, message, event_data)
            else:
                self.logger.error(f"Unknown push notification service: {service}")
                
        except Exception as e:
            self.logger.error(f"Failed to send push notification: {e}")
    
    def _send_pushover(self, title: str, message: str, event_data: Dict = None):
        """Send Pushover notification"""
        url = "https://api.pushover.net/1/messages.json"
        
        data = {
            'token': self.config['push']['api_key'],
            'user': self.config['push']['user_key'],
            'title': title,
            'message': message,
            'priority': 1 if event_data and event_data.get('max_db', 0) > 85 else 0
        }
        
        response = requests.post(url, data=data)
        if response.status_code == 200:
            self.logger.info("Pushover notification sent successfully")
        else:
            self.logger.error(f"Pushover notification failed: {response.text}")
    
    def _send_slack(self, title: str, message: str, event_data: Dict = None):
        """Send Slack notification"""
        webhook_url = self.config['push']['webhook_url']
        
        color = "danger" if event_data and event_data.get('max_db', 0) > 85 else "warning"
        
        payload = {
            "text": title,
            "attachments": [
                {
                    "color": color,
                    "title": "Noise Alert Details",
                    "text": message,
                    "fields": []
                }
            ]
        }
        
        if event_data:
            payload["attachments"][0]["fields"] = [
                {
                    "title": "Maximum Level",
                    "value": f"{event_data['max_db']:.1f} dB",
                    "short": True
                },
                {
                    "title": "Duration",
                    "value": f"{event_data['duration_ms'] / 1000:.1f}s",
                    "short": True
                },
                {
                    "title": "Time",
                    "value": datetime.fromtimestamp(event_data['start_ts']).strftime('%Y-%m-%d %H:%M:%S'),
                    "short": False
                }
            ]
        
        response = requests.post(webhook_url, json=payload)
        if response.status_code == 200:
            self.logger.info("Slack notification sent successfully")
        else:
            self.logger.error(f"Slack notification failed: {response.text}")
    
    def _send_discord(self, title: str, message: str, event_data: Dict = None):
        """Send Discord notification"""
        webhook_url = self.config['push']['webhook_url']
        
        embed = {
            "title": title,
            "description": message,
            "color": 0xff0000 if event_data and event_data.get('max_db', 0) > 85 else 0xff9900,
            "timestamp": datetime.utcnow().isoformat()
        }
        
        if event_data:
            embed["fields"] = [
                {
                    "name": "Maximum Level",
                    "value": f"{event_data['max_db']:.1f} dB",
                    "inline": True
                },
                {
                    "name": "Duration",
                    "value": f"{event_data['duration_ms'] / 1000:.1f} seconds",
                    "inline": True
                },
                {
                    "name": "Time",
                    "value": datetime.fromtimestamp(event_data['start_ts']).strftime('%Y-%m-%d %H:%M:%S'),
                    "inline": False
                }
            ]
        
        payload = {
            "embeds": [embed]
        }
        
        response = requests.post(webhook_url, json=payload)
        if response.status_code == 204:
            self.logger.info("Discord notification sent successfully")
        else:
            self.logger.error(f"Discord notification failed: {response.text}")
    
    def check_for_alerts(self):
        """Check database for new events that require alerts"""
        try:
            conn = self.connect_database()
            cursor = conn.cursor()
            
            # Check for unnotified events above threshold
            immediate_threshold = self.config['thresholds']['immediate_alert_db']
            sustained_threshold = self.config['thresholds']['sustained_alert_db']
            sustained_duration = self.config['thresholds']['sustained_duration_seconds'] * 1000  # Convert to ms
            
            # Immediate alerts for high dB events
            cursor.execute("""
                SELECT * FROM events 
                WHERE max_db >= ? AND notified = 0
                ORDER BY start_ts DESC
            """, (immediate_threshold,))
            
            immediate_events = cursor.fetchall()
            
            for event in immediate_events:
                event_dict = dict(event)
                
                if self.should_send_alert('immediate', event_dict):
                    subject = f"🚨 URGENT: High Noise Alert - {event_dict['max_db']:.1f} dB"
                    message = f"Immediate noise alert triggered! Level reached {event_dict['max_db']:.1f} dB at {datetime.fromtimestamp(event_dict['start_ts']).strftime('%H:%M:%S')}."
                    
                    # Send all types of alerts for immediate events
                    self.send_email_alert(subject, message, event_dict)
                    self.send_sms_alert(message, event_dict)
                    self.send_push_notification(subject, message, event_dict)
                    
                    # Mark as notified
                    cursor.execute("UPDATE events SET notified = 1 WHERE id = ?", (event_dict['id'],))
            
            # Sustained alerts for prolonged moderate noise
            cursor.execute("""
                SELECT * FROM events 
                WHERE max_db >= ? AND duration_ms >= ? AND notified = 0
                ORDER BY start_ts DESC
            """, (sustained_threshold, sustained_duration))
            
            sustained_events = cursor.fetchall()
            
            for event in sustained_events:
                event_dict = dict(event)
                
                if self.should_send_alert('sustained', event_dict):
                    subject = f"⚠️ Sustained Noise Alert - {event_dict['max_db']:.1f} dB"
                    message = f"Sustained noise detected! Level of {event_dict['max_db']:.1f} dB maintained for {event_dict['duration_ms'] / 1000:.1f} seconds."
                    
                    # Send email and push only for sustained events (not SMS to avoid spam)
                    self.send_email_alert(subject, message, event_dict)
                    self.send_push_notification(subject, message, event_dict)
                    
                    # Mark as notified
                    cursor.execute("UPDATE events SET notified = 1 WHERE id = ?", (event_dict['id'],))
            
            conn.commit()
            conn.close()
            
            if immediate_events or sustained_events:
                self.logger.info(f"Processed {len(immediate_events)} immediate and {len(sustained_events)} sustained alerts")
            
        except Exception as e:
            self.logger.error(f"Error checking for alerts: {e}")
    
    def send_test_alert(self):
        """Send a test alert to verify configuration"""
        test_event = {
            'start_ts': time.time(),
            'max_db': 85.5,
            'avg_db': 82.1,
            'duration_ms': 5000,
            'id': 'test'
        }
        
        subject = "🔧 NoiseGuard Test Alert"
        message = "This is a test alert to verify your NoiseGuard alert configuration is working correctly."
        
        self.logger.info("Sending test alerts...")
        
        try:
            self.send_email_alert(subject, message, test_event)
            self.send_sms_alert("Test alert from NoiseGuard system", test_event)
            self.send_push_notification(subject, message, test_event)
            self.logger.info("Test alerts sent successfully")
        except Exception as e:
            self.logger.error(f"Error sending test alerts: {e}")
    
    def run(self):
        """Main monitoring loop"""
        self.logger.info("NoiseGuard Alert Service starting...")
        
        while not self.stop_event.wait(self.config['check_interval']):
            self.check_for_alerts()
        
        self.logger.info("NoiseGuard Alert Service stopped")
    
    def stop(self):
        """Stop the alert service"""
        self.stop_event.set()

def main():
    parser = argparse.ArgumentParser(description='NoiseGuard Alert Service')
    parser.add_argument('--config', default='alert_config.json', help='Configuration file path')
    parser.add_argument('--test', action='store_true', help='Send test alerts and exit')
    parser.add_argument('--daemon', action='store_true', help='Run as daemon')
    
    args = parser.parse_args()
    
    alert_service = AlertService(args.config)
    
    if args.test:
        alert_service.send_test_alert()
        return 0
    
    try:
        if args.daemon:
            # In production, you might want to use proper daemonization
            alert_service.run()
        else:
            # Run in foreground
            alert_service.run()
            
    except KeyboardInterrupt:
        print("\nShutting down...")
        alert_service.stop()
    except Exception as e:
        print(f"Error: {e}")
        return 1
    
    return 0

if __name__ == '__main__':
    exit(main())
