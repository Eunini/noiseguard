const express = require('express');
const cors = require('cors');
const WebSocket = require('ws');
const sqlite3 = require('sqlite3').verbose();
const bodyParser = require('body-parser');
const helmet = require('helmet');
const morgan = require('morgan');
const compression = require('compression');
const rateLimit = require('express-rate-limit');
require('dotenv').config();

const app = express();
const PORT = process.env.PORT || 3001;
const WS_PORT = process.env.WS_PORT || 3002;
const DB_PATH = process.env.DB_PATH || '/var/lib/noiseguard/noiseguard.db';

// Middleware
app.use(helmet());
app.use(compression());
app.use(morgan('combined'));
app.use(cors({
    origin: process.env.FRONTEND_URL || 'http://localhost:3000',
    credentials: true
}));
app.use(bodyParser.json());
app.use(bodyParser.urlencoded({ extended: true }));

// Rate limiting
const limiter = rateLimit({
    windowMs: 15 * 60 * 1000, // 15 minutes
    max: 100, // limit each IP to 100 requests per windowMs
    message: 'Too many requests from this IP, please try again later.'
});
app.use('/api/', limiter);

// Database connection
const db = new sqlite3.Database(DB_PATH, (err) => {
    if (err) {
        console.error('Error opening database:', err.message);
        process.exit(1);
    }
    console.log('Connected to SQLite database');
});

// WebSocket server for real-time updates
const wss = new WebSocket.Server({ port: WS_PORT });
console.log(`WebSocket server started on port ${WS_PORT}`);

wss.on('connection', (ws) => {
    console.log('Client connected to WebSocket');
    
    ws.on('close', () => {
        console.log('Client disconnected from WebSocket');
    });
    
    ws.on('error', (error) => {
        console.error('WebSocket error:', error);
    });
});

// Broadcast to all connected WebSocket clients
function broadcast(data) {
    wss.clients.forEach((client) => {
        if (client.readyState === WebSocket.OPEN) {
            client.send(JSON.stringify(data));
        }
    });
}

// API Routes

// Get system status
app.get('/api/status', (req, res) => {
    const query = `
        SELECT 
            COUNT(*) as total_samples,
            AVG(db) as avg_db,
            MAX(db) as max_db,
            MIN(db) as min_db
        FROM samples 
        WHERE timestamp > datetime('now', '-24 hours')
    `;
    
    db.get(query, (err, row) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        res.json({
            status: 'running',
            timestamp: new Date().toISOString(),
            last_24h: row
        });
    });
});

// Get recent samples
app.get('/api/samples', (req, res) => {
    const limit = Math.min(parseInt(req.query.limit) || 100, 1000);
    const hours = Math.min(parseInt(req.query.hours) || 24, 168); // Max 1 week
    
    const query = `
        SELECT timestamp, rms, db, peak 
        FROM samples 
        WHERE timestamp > datetime('now', '-${hours} hours')
        ORDER BY timestamp DESC 
        LIMIT ?
    `;
    
    db.all(query, [limit], (err, rows) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        res.json({
            samples: rows.reverse(), // Return in chronological order
            count: rows.length,
            hours: hours
        });
    });
});

// Get recent events
app.get('/api/events', (req, res) => {
    const limit = Math.min(parseInt(req.query.limit) || 50, 500);
    const hours = Math.min(parseInt(req.query.hours) || 24, 168);
    
    const query = `
        SELECT id, start_ts, end_ts, duration_ms, max_db, avg_db, notified
        FROM events 
        WHERE start_ts > datetime('now', '-${hours} hours')
        ORDER BY start_ts DESC 
        LIMIT ?
    `;
    
    db.all(query, [limit], (err, rows) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        res.json({
            events: rows,
            count: rows.length,
            hours: hours
        });
    });
});

// Get aggregated data for charts
app.get('/api/chart-data', (req, res) => {
    const hours = Math.min(parseInt(req.query.hours) || 24, 168);
    const interval = req.query.interval || 'hour'; // hour, day
    
    let groupBy, timeFormat;
    switch (interval) {
        case 'hour':
            groupBy = "strftime('%Y-%m-%d %H:00:00', datetime(timestamp, 'unixepoch'))";
            timeFormat = '%Y-%m-%d %H:00:00';
            break;
        case 'day':
            groupBy = "strftime('%Y-%m-%d', datetime(timestamp, 'unixepoch'))";
            timeFormat = '%Y-%m-%d';
            break;
        default:
            groupBy = "strftime('%Y-%m-%d %H:00:00', datetime(timestamp, 'unixepoch'))";
            timeFormat = '%Y-%m-%d %H:00:00';
    }
    
    const query = `
        SELECT 
            ${groupBy} as time_group,
            AVG(db) as avg_db,
            MAX(db) as max_db,
            MIN(db) as min_db,
            COUNT(*) as sample_count
        FROM samples 
        WHERE timestamp > datetime('now', '-${hours} hours')
        GROUP BY ${groupBy}
        ORDER BY time_group
    `;
    
    db.all(query, (err, rows) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        res.json({
            data: rows,
            interval: interval,
            hours: hours
        });
    });
});

// Get configuration
app.get('/api/config', (req, res) => {
    const query = 'SELECT key, value FROM config';
    
    db.all(query, (err, rows) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        const config = {};
        rows.forEach(row => {
            try {
                config[row.key] = JSON.parse(row.value);
            } catch (e) {
                config[row.key] = row.value;
            }
        });
        
        res.json(config);
    });
});

// Update configuration
app.post('/api/config', (req, res) => {
    const updates = req.body;
    
    if (!updates || typeof updates !== 'object') {
        return res.status(400).json({ error: 'Invalid configuration data' });
    }
    
    const stmt = db.prepare('INSERT OR REPLACE INTO config (key, value) VALUES (?, ?)');
    
    try {
        Object.entries(updates).forEach(([key, value]) => {
            const valueStr = typeof value === 'object' ? JSON.stringify(value) : String(value);
            stmt.run(key, valueStr);
        });
        
        stmt.finalize();
        
        // Broadcast configuration update to WebSocket clients
        broadcast({
            type: 'config_update',
            data: updates
        });
        
        res.json({ success: true, message: 'Configuration updated' });
        
    } catch (error) {
        console.error('Error updating configuration:', error);
        res.status(500).json({ error: 'Failed to update configuration' });
    }
});

// Get statistics
app.get('/api/statistics', (req, res) => {
    const hours = Math.min(parseInt(req.query.hours) || 24, 168);
    
    const samplesQuery = `
        SELECT 
            COUNT(*) as total_samples,
            AVG(db) as avg_db,
            MAX(db) as max_db,
            MIN(db) as min_db,
            (
                SELECT COUNT(*) 
                FROM samples s2 
                WHERE s2.timestamp > datetime('now', '-${hours} hours')
                AND s2.db > (
                    SELECT AVG(db) + (2 * (
                        SELECT 
                            sqrt(avg((db - sub.mean_db) * (db - sub.mean_db)))
                        FROM samples, (SELECT AVG(db) as mean_db FROM samples) sub
                        WHERE timestamp > datetime('now', '-${hours} hours')
                    ))
                    FROM samples 
                    WHERE timestamp > datetime('now', '-${hours} hours')
                )
            ) as anomalies
        FROM samples 
        WHERE timestamp > datetime('now', '-${hours} hours')
    `;
    
    const eventsQuery = `
        SELECT 
            COUNT(*) as total_events,
            AVG(duration_ms) as avg_duration,
            MAX(max_db) as max_event_db,
            AVG(max_db) as avg_event_db
        FROM events 
        WHERE start_ts > datetime('now', '-${hours} hours')
    `;
    
    db.get(samplesQuery, (err, samplesStats) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        db.get(eventsQuery, (err, eventsStats) => {
            if (err) {
                console.error('Database error:', err);
                return res.status(500).json({ error: 'Database error' });
            }
            
            res.json({
                samples: samplesStats,
                events: eventsStats,
                hours: hours,
                timestamp: new Date().toISOString()
            });
        });
    });
});

// Get hourly breakdown
app.get('/api/hourly-breakdown', (req, res) => {
    const hours = Math.min(parseInt(req.query.hours) || 24, 168);
    
    const query = `
        SELECT 
            strftime('%H', datetime(timestamp, 'unixepoch')) as hour,
            AVG(db) as avg_db,
            MAX(db) as max_db,
            COUNT(*) as sample_count,
            (
                SELECT COUNT(*) 
                FROM events e 
                WHERE strftime('%H', datetime(e.start_ts, 'unixepoch')) = hour
                AND e.start_ts > datetime('now', '-${hours} hours')
            ) as event_count
        FROM samples 
        WHERE timestamp > datetime('now', '-${hours} hours')
        GROUP BY hour
        ORDER BY hour
    `;
    
    db.all(query, (err, rows) => {
        if (err) {
            console.error('Database error:', err);
            return res.status(500).json({ error: 'Database error' });
        }
        
        res.json({
            breakdown: rows,
            hours: hours
        });
    });
});

// Health check
app.get('/health', (req, res) => {
    res.json({ 
        status: 'healthy', 
        timestamp: new Date().toISOString(),
        uptime: process.uptime()
    });
});

// Error handling middleware
app.use((err, req, res, next) => {
    console.error('Unhandled error:', err);
    res.status(500).json({ error: 'Internal server error' });
});

// 404 handler
app.use((req, res) => {
    res.status(404).json({ error: 'Not found' });
});

// Start server
app.listen(PORT, () => {
    console.log(`NoiseGuard Dashboard API server running on port ${PORT}`);
});

// Graceful shutdown
process.on('SIGINT', () => {
    console.log('Shutting down gracefully...');
    db.close((err) => {
        if (err) {
            console.error('Error closing database:', err);
        } else {
            console.log('Database connection closed');
        }
        process.exit(0);
    });
});

// Simulate real-time data updates (remove in production if edge agent provides WebSocket)
setInterval(() => {
    // Get latest sample and broadcast to clients
    db.get('SELECT * FROM samples ORDER BY timestamp DESC LIMIT 1', (err, row) => {
        if (!err && row) {
            broadcast({
                type: 'sample_update',
                data: row
            });
        }
    });
}, 1000); // Every second
