#!/usr/bin/env python3
"""
NoiseGuard Reporter - Generate daily/weekly reports with charts
"""

import sqlite3
import matplotlib.pyplot as plt
import matplotlib.dates as mdates
from datetime import datetime, timedelta
import pandas as pd
import argparse
import json
import os
import smtplib
from email.mime.multipart import MIMEMultipart
from email.mime.text import MIMEText
from email.mime.base import MIMEBase
from email import encoders
from reportlab.lib.pagesizes import letter, A4
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Image, Table, TableStyle
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib.units import inch
from reportlab.lib import colors
import tempfile
import logging

class NoiseGuardReporter:
    def __init__(self, config_path='config.json'):
        self.config = self.load_config(config_path)
        self.setup_logging()
        
    def load_config(self, config_path):
        """Load configuration from JSON file"""
        default_config = {
            "database_path": "/var/lib/noiseguard/noiseguard.db",
            "output_directory": "./reports",
            "chart_width": 12,
            "chart_height": 8,
            "chart_dpi": 300,
            "email": {
                "enabled": False,
                "smtp_server": "smtp.gmail.com",
                "smtp_port": 587,
                "username": "",
                "password": "",
                "to_addresses": [],
                "from_address": ""
            },
            "report_title": "NoiseGuard Monitoring Report",
            "timezone": "UTC"
        }
        
        if os.path.exists(config_path):
            with open(config_path, 'r') as f:
                user_config = json.load(f)
                default_config.update(user_config)
        
        return default_config
    
    def setup_logging(self):
        """Setup logging configuration"""
        logging.basicConfig(
            level=logging.INFO,
            format='%(asctime)s - %(levelname)s - %(message)s',
            handlers=[
                logging.FileHandler('reporter.log'),
                logging.StreamHandler()
            ]
        )
        self.logger = logging.getLogger(__name__)
    
    def connect_database(self):
        """Connect to SQLite database"""
        try:
            conn = sqlite3.connect(self.config['database_path'])
            conn.row_factory = sqlite3.Row  # Enable dict-like access
            return conn
        except sqlite3.Error as e:
            self.logger.error(f"Database connection failed: {e}")
            raise
    
    def get_data_range(self, days=1):
        """Get data for the specified number of days"""
        end_time = datetime.now()
        start_time = end_time - timedelta(days=days)
        
        conn = self.connect_database()
        
        # Get samples
        samples_query = """
        SELECT timestamp, db, peak, rms 
        FROM samples 
        WHERE timestamp >= ? AND timestamp <= ?
        ORDER BY timestamp
        """
        
        samples = pd.read_sql_query(
            samples_query, 
            conn, 
            params=[start_time.timestamp(), end_time.timestamp()]
        )
        
        # Get events
        events_query = """
        SELECT start_ts, end_ts, duration_ms, max_db, avg_db 
        FROM events 
        WHERE start_ts >= ? AND start_ts <= ?
        ORDER BY start_ts
        """
        
        events = pd.read_sql_query(
            events_query,
            conn,
            params=[start_time.timestamp(), end_time.timestamp()]
        )
        
        conn.close()
        
        # Convert timestamps to datetime
        if not samples.empty:
            samples['datetime'] = pd.to_datetime(samples['timestamp'], unit='s')
        
        if not events.empty:
            events['start_datetime'] = pd.to_datetime(events['start_ts'], unit='s')
            events['end_datetime'] = pd.to_datetime(events['end_ts'], unit='s')
        
        return samples, events
    
    def create_noise_level_chart(self, samples, title="Noise Level Over Time"):
        """Create noise level chart"""
        plt.style.use('seaborn-v0_8')
        fig, ax = plt.subplots(figsize=(self.config['chart_width'], self.config['chart_height']))
        
        if not samples.empty:
            ax.plot(samples['datetime'], samples['db'], 
                   label='Noise Level (dB)', color='#2E86AB', linewidth=1)
            
            # Add threshold line if available
            # You could add this from config or calculate average + std
            threshold = samples['db'].mean() + samples['db'].std()
            ax.axhline(y=threshold, color='red', linestyle='--', 
                      label=f'Alert Threshold ({threshold:.1f} dB)')
        
        ax.set_xlabel('Time')
        ax.set_ylabel('Noise Level (dB)')
        ax.set_title(title)
        ax.legend()
        ax.grid(True, alpha=0.3)
        
        # Format x-axis
        ax.xaxis.set_major_formatter(mdates.DateFormatter('%H:%M'))
        ax.xaxis.set_major_locator(mdates.HourLocator(interval=2))
        plt.xticks(rotation=45)
        
        plt.tight_layout()
        return fig
    
    def create_events_chart(self, events, title="Noise Events"):
        """Create events chart"""
        fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(self.config['chart_width'], self.config['chart_height']))
        
        if not events.empty:
            # Events over time
            ax1.scatter(events['start_datetime'], events['max_db'], 
                       alpha=0.7, c=events['max_db'], cmap='Reds', s=60)
            ax1.set_ylabel('Max dB Level')
            ax1.set_title('Noise Events by Time and Intensity')
            ax1.grid(True, alpha=0.3)
            
            # Duration histogram
            ax2.hist(events['duration_ms'] / 1000, bins=20, color='#A23B72', alpha=0.7)
            ax2.set_xlabel('Duration (seconds)')
            ax2.set_ylabel('Number of Events')
            ax2.set_title('Event Duration Distribution')
            ax2.grid(True, alpha=0.3)
        else:
            ax1.text(0.5, 0.5, 'No events recorded', ha='center', va='center', transform=ax1.transAxes)
            ax2.text(0.5, 0.5, 'No events recorded', ha='center', va='center', transform=ax2.transAxes)
        
        plt.tight_layout()
        return fig
    
    def create_statistics_chart(self, samples, events, title="Statistics Summary"):
        """Create statistics summary chart"""
        fig, ((ax1, ax2), (ax3, ax4)) = plt.subplots(2, 2, figsize=(self.config['chart_width'], self.config['chart_height']))
        
        if not samples.empty:
            # Noise level distribution
            ax1.hist(samples['db'], bins=30, color='#F18F01', alpha=0.7)
            ax1.set_xlabel('Noise Level (dB)')
            ax1.set_ylabel('Frequency')
            ax1.set_title('Noise Level Distribution')
            ax1.axvline(samples['db'].mean(), color='red', linestyle='--', label=f'Mean: {samples['db'].mean():.1f} dB')
            ax1.legend()
            ax1.grid(True, alpha=0.3)
            
            # Hourly average
            samples['hour'] = samples['datetime'].dt.hour
            hourly_avg = samples.groupby('hour')['db'].mean()
            ax2.bar(hourly_avg.index, hourly_avg.values, color='#C73E1D', alpha=0.7)
            ax2.set_xlabel('Hour of Day')
            ax2.set_ylabel('Average dB')
            ax2.set_title('Average Noise by Hour')
            ax2.grid(True, alpha=0.3)
        
        if not events.empty:
            # Events by hour
            events['hour'] = events['start_datetime'].dt.hour
            events_by_hour = events.groupby('hour').size()
            ax3.bar(events_by_hour.index, events_by_hour.values, color='#8E44AD', alpha=0.7)
            ax3.set_xlabel('Hour of Day')
            ax3.set_ylabel('Number of Events')
            ax3.set_title('Noise Events by Hour')
            ax3.grid(True, alpha=0.3)
            
            # Event intensity vs duration
            ax4.scatter(events['duration_ms'] / 1000, events['max_db'], 
                       alpha=0.6, c=events['max_db'], cmap='plasma')
            ax4.set_xlabel('Duration (seconds)')
            ax4.set_ylabel('Max dB Level')
            ax4.set_title('Event Intensity vs Duration')
            ax4.grid(True, alpha=0.3)
        
        plt.tight_layout()
        return fig
    
    def generate_html_report(self, samples, events, period_days, output_path):
        """Generate HTML report"""
        # Calculate statistics
        stats = {}
        if not samples.empty:
            stats.update({
                'total_samples': len(samples),
                'avg_db': samples['db'].mean(),
                'max_db': samples['db'].max(),
                'min_db': samples['db'].min(),
                'std_db': samples['db'].std()
            })
        
        if not events.empty:
            stats.update({
                'total_events': len(events),
                'avg_event_duration': events['duration_ms'].mean() / 1000,
                'max_event_db': events['max_db'].max(),
                'avg_event_db': events['avg_db'].mean()
            })
        else:
            stats.update({
                'total_events': 0,
                'avg_event_duration': 0,
                'max_event_db': 0,
                'avg_event_db': 0
            })
        
        # Create charts and save as images
        chart_files = []
        
        # Noise level chart
        fig1 = self.create_noise_level_chart(samples, f"Noise Level - Last {period_days} Days")
        chart1_path = os.path.join(os.path.dirname(output_path), 'noise_levels.png')
        fig1.savefig(chart1_path, dpi=self.config['chart_dpi'], bbox_inches='tight')
        chart_files.append(chart1_path)
        plt.close(fig1)
        
        # Events chart
        fig2 = self.create_events_chart(events, f"Noise Events - Last {period_days} Days")
        chart2_path = os.path.join(os.path.dirname(output_path), 'events.png')
        fig2.savefig(chart2_path, dpi=self.config['chart_dpi'], bbox_inches='tight')
        chart_files.append(chart2_path)
        plt.close(fig2)
        
        # Statistics chart
        fig3 = self.create_statistics_chart(samples, events, f"Statistics - Last {period_days} Days")
        chart3_path = os.path.join(os.path.dirname(output_path), 'statistics.png')
        fig3.savefig(chart3_path, dpi=self.config['chart_dpi'], bbox_inches='tight')
        chart_files.append(chart3_path)
        plt.close(fig3)
        
        # Generate HTML
        html_content = f"""
        <!DOCTYPE html>
        <html>
        <head>
            <title>{self.config['report_title']}</title>
            <style>
                body {{ font-family: Arial, sans-serif; margin: 40px; }}
                .header {{ background-color: #2E86AB; color: white; padding: 20px; text-align: center; }}
                .stats {{ display: flex; justify-content: space-around; margin: 20px 0; }}
                .stat-box {{ background-color: #f0f0f0; padding: 15px; border-radius: 5px; text-align: center; }}
                .chart {{ margin: 20px 0; text-align: center; }}
                .chart img {{ max-width: 100%; height: auto; }}
                table {{ width: 100%; border-collapse: collapse; margin: 20px 0; }}
                th, td {{ border: 1px solid #ddd; padding: 8px; text-align: left; }}
                th {{ background-color: #f2f2f2; }}
            </style>
        </head>
        <body>
            <div class="header">
                <h1>{self.config['report_title']}</h1>
                <p>Report Period: {period_days} days ending {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}</p>
            </div>
            
            <div class="stats">
                <div class="stat-box">
                    <h3>Total Samples</h3>
                    <p>{stats.get('total_samples', 0):,}</p>
                </div>
                <div class="stat-box">
                    <h3>Average Noise Level</h3>
                    <p>{stats.get('avg_db', 0):.1f} dB</p>
                </div>
                <div class="stat-box">
                    <h3>Total Events</h3>
                    <p>{stats.get('total_events', 0)}</p>
                </div>
                <div class="stat-box">
                    <h3>Max Noise Level</h3>
                    <p>{stats.get('max_db', 0):.1f} dB</p>
                </div>
            </div>
            
            <div class="chart">
                <h2>Noise Level Timeline</h2>
                <img src="noise_levels.png" alt="Noise Level Chart">
            </div>
            
            <div class="chart">
                <h2>Noise Events</h2>
                <img src="events.png" alt="Events Chart">
            </div>
            
            <div class="chart">
                <h2>Statistics Summary</h2>
                <img src="statistics.png" alt="Statistics Chart">
            </div>
            
            <h2>Recent Events</h2>
        """
        
        # Add events table
        if not events.empty:
            html_content += "<table><tr><th>Start Time</th><th>Duration (s)</th><th>Max dB</th><th>Avg dB</th></tr>"
            for _, event in events.head(20).iterrows():
                html_content += f"""
                <tr>
                    <td>{event['start_datetime'].strftime('%Y-%m-%d %H:%M:%S')}</td>
                    <td>{event['duration_ms'] / 1000:.1f}</td>
                    <td>{event['max_db']:.1f}</td>
                    <td>{event['avg_db']:.1f}</td>
                </tr>
                """
            html_content += "</table>"
        else:
            html_content += "<p>No events recorded during this period.</p>"
        
        html_content += """
            </body>
            </html>
        """
        
        # Write HTML file
        with open(output_path, 'w') as f:
            f.write(html_content)
        
        return chart_files
    
    def generate_pdf_report(self, samples, events, period_days, output_path):
        """Generate PDF report"""
        doc = SimpleDocTemplate(output_path, pagesize=A4)
        styles = getSampleStyleSheet()
        story = []
        
        # Title
        title_style = ParagraphStyle(
            'CustomTitle',
            parent=styles['Heading1'],
            fontSize=18,
            spaceAfter=30,
            alignment=1  # Center
        )
        story.append(Paragraph(self.config['report_title'], title_style))
        story.append(Paragraph(f"Report Period: {period_days} days ending {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}", styles['Normal']))
        story.append(Spacer(1, 20))
        
        # Statistics table
        if not samples.empty:
            stats_data = [
                ['Metric', 'Value'],
                ['Total Samples', f"{len(samples):,}"],
                ['Average Noise Level', f"{samples['db'].mean():.1f} dB"],
                ['Maximum Noise Level', f"{samples['db'].max():.1f} dB"],
                ['Minimum Noise Level', f"{samples['db'].min():.1f} dB"],
                ['Standard Deviation', f"{samples['db'].std():.1f} dB"],
                ['Total Events', f"{len(events) if not events.empty else 0}"]
            ]
            
            stats_table = Table(stats_data)
            stats_table.setStyle(TableStyle([
                ('BACKGROUND', (0, 0), (-1, 0), colors.grey),
                ('TEXTCOLOR', (0, 0), (-1, 0), colors.whitesmoke),
                ('ALIGN', (0, 0), (-1, -1), 'CENTER'),
                ('FONTNAME', (0, 0), (-1, 0), 'Helvetica-Bold'),
                ('FONTSIZE', (0, 0), (-1, 0), 14),
                ('BOTTOMPADDING', (0, 0), (-1, 0), 12),
                ('BACKGROUND', (0, 1), (-1, -1), colors.beige),
                ('GRID', (0, 0), (-1, -1), 1, colors.black)
            ]))
            
            story.append(Paragraph("Summary Statistics", styles['Heading2']))
            story.append(stats_table)
            story.append(Spacer(1, 20))
        
        # Charts (create temporary files)
        temp_dir = tempfile.mkdtemp()
        
        try:
            # Noise level chart
            fig1 = self.create_noise_level_chart(samples, f"Noise Level - Last {period_days} Days")
            chart1_path = os.path.join(temp_dir, 'noise_levels.png')
            fig1.savefig(chart1_path, dpi=200, bbox_inches='tight')
            plt.close(fig1)
            
            story.append(Paragraph("Noise Level Timeline", styles['Heading2']))
            story.append(Image(chart1_path, width=7*inch, height=4*inch))
            story.append(Spacer(1, 20))
            
            # Events chart
            fig2 = self.create_events_chart(events, f"Noise Events - Last {period_days} Days")
            chart2_path = os.path.join(temp_dir, 'events.png')
            fig2.savefig(chart2_path, dpi=200, bbox_inches='tight')
            plt.close(fig2)
            
            story.append(Paragraph("Noise Events", styles['Heading2']))
            story.append(Image(chart2_path, width=7*inch, height=4*inch))
            story.append(Spacer(1, 20))
            
            # Recent events table
            if not events.empty:
                story.append(Paragraph("Recent Events", styles['Heading2']))
                
                events_data = [['Start Time', 'Duration (s)', 'Max dB', 'Avg dB']]
                for _, event in events.head(10).iterrows():
                    events_data.append([
                        event['start_datetime'].strftime('%Y-%m-%d %H:%M:%S'),
                        f"{event['duration_ms'] / 1000:.1f}",
                        f"{event['max_db']:.1f}",
                        f"{event['avg_db']:.1f}"
                    ])
                
                events_table = Table(events_data)
                events_table.setStyle(TableStyle([
                    ('BACKGROUND', (0, 0), (-1, 0), colors.grey),
                    ('TEXTCOLOR', (0, 0), (-1, 0), colors.whitesmoke),
                    ('ALIGN', (0, 0), (-1, -1), 'CENTER'),
                    ('FONTNAME', (0, 0), (-1, 0), 'Helvetica-Bold'),
                    ('FONTSIZE', (0, 0), (-1, 0), 10),
                    ('BOTTOMPADDING', (0, 0), (-1, 0), 12),
                    ('BACKGROUND', (0, 1), (-1, -1), colors.beige),
                    ('GRID', (0, 0), (-1, -1), 1, colors.black)
                ]))
                
                story.append(events_table)
        
        finally:
            # Build PDF
            doc.build(story)
            
            # Clean up temporary files
            import shutil
            shutil.rmtree(temp_dir)
    
    def send_email(self, report_files, period_days):
        """Send report via email"""
        if not self.config['email']['enabled']:
            self.logger.info("Email sending disabled")
            return
        
        try:
            msg = MIMEMultipart()
            msg['From'] = self.config['email']['from_address']
            msg['To'] = ', '.join(self.config['email']['to_addresses'])
            msg['Subject'] = f"NoiseGuard Report - {period_days} days"
            
            body = f"""
            NoiseGuard Monitoring Report
            
            Period: {period_days} days ending {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}
            
            Please find the attached reports.
            
            Best regards,
            NoiseGuard System
            """
            
            msg.attach(MIMEText(body, 'plain'))
            
            # Attach files
            for file_path in report_files:
                if os.path.exists(file_path):
                    with open(file_path, "rb") as attachment:
                        part = MIMEBase('application', 'octet-stream')
                        part.set_payload(attachment.read())
                    
                    encoders.encode_base64(part)
                    part.add_header(
                        'Content-Disposition',
                        f'attachment; filename= {os.path.basename(file_path)}'
                    )
                    msg.attach(part)
            
            # Send email
            server = smtplib.SMTP(self.config['email']['smtp_server'], self.config['email']['smtp_port'])
            server.starttls()
            server.login(self.config['email']['username'], self.config['email']['password'])
            text = msg.as_string()
            server.sendmail(self.config['email']['from_address'], self.config['email']['to_addresses'], text)
            server.quit()
            
            self.logger.info("Report sent via email successfully")
            
        except Exception as e:
            self.logger.error(f"Failed to send email: {e}")
    
    def generate_report(self, period_days=1, output_format='both'):
        """Generate report for specified period"""
        self.logger.info(f"Generating {period_days}-day report...")
        
        # Create output directory
        os.makedirs(self.config['output_directory'], exist_ok=True)
        
        # Get data
        samples, events = self.get_data_range(period_days)
        
        # Generate timestamp for files
        timestamp = datetime.now().strftime('%Y%m%d_%H%M%S')
        
        report_files = []
        
        if output_format in ['html', 'both']:
            html_path = os.path.join(self.config['output_directory'], f'noiseguard_report_{period_days}d_{timestamp}.html')
            chart_files = self.generate_html_report(samples, events, period_days, html_path)
            report_files.append(html_path)
            report_files.extend(chart_files)
            self.logger.info(f"HTML report generated: {html_path}")
        
        if output_format in ['pdf', 'both']:
            pdf_path = os.path.join(self.config['output_directory'], f'noiseguard_report_{period_days}d_{timestamp}.pdf')
            self.generate_pdf_report(samples, events, period_days, pdf_path)
            report_files.append(pdf_path)
            self.logger.info(f"PDF report generated: {pdf_path}")
        
        # Send email if configured
        self.send_email(report_files, period_days)
        
        return report_files

def main():
    parser = argparse.ArgumentParser(description='NoiseGuard Report Generator')
    parser.add_argument('--config', default='config.json', help='Configuration file path')
    parser.add_argument('--days', type=int, default=1, help='Number of days to include in report')
    parser.add_argument('--format', choices=['html', 'pdf', 'both'], default='both', help='Output format')
    parser.add_argument('--output-dir', help='Output directory (overrides config)')
    
    args = parser.parse_args()
    
    reporter = NoiseGuardReporter(args.config)
    
    if args.output_dir:
        reporter.config['output_directory'] = args.output_dir
    
    try:
        report_files = reporter.generate_report(args.days, args.format)
        print(f"Report generation completed. Files generated:")
        for file_path in report_files:
            print(f"  - {file_path}")
    
    except Exception as e:
        print(f"Error generating report: {e}")
        return 1
    
    return 0

if __name__ == '__main__':
    exit(main())
