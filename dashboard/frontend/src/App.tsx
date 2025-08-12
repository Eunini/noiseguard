/* eslint-disable @typescript-eslint/no-use-before-define */
import React, { useState, useEffect, useCallback } from 'react';
import {
  Container,
  Grid,
  Paper,
  Typography,
  Box,
  Tab,
  Tabs,
  AppBar,
  Toolbar,
  IconButton,
  Badge,
  Snackbar,
  Alert
} from '@mui/material';
import {
  Dashboard as DashboardIcon,
  Settings as SettingsIcon,
  Assessment as ReportsIcon,
  Notifications as NotificationsIcon
} from '@mui/icons-material';

import NoiseGauge from './components/NoiseGauge';
import NoiseChart from './components/NoiseChart';
import EventsList from './components/EventsList';
import ConfigPanel from './components/ConfigPanel';

import ApiService from './services/api';
import WebSocketService from './services/websocket';

import { 
  AudioSample, 
  NoiseEvent, 
  ChartDataPoint, 
  SystemStatus, 
  Statistics, 
  Config 
} from './types';

interface TabPanelProps {
  children?: React.ReactNode;
  index: number;
  value: number;
}

function TabPanel({ children, value, index }: TabPanelProps) {
  return (
    <div role="tabpanel" hidden={value !== index}>
      {value === index && <Box sx={{ p: 3 }}>{children}</Box>}
    </div>
  );
}

const App: React.FC = () => {
  const [tabValue, setTabValue] = useState(0);
  const [currentLevel, setCurrentLevel] = useState(0);
  const [threshold, setThreshold] = useState(65);
  const [_samples, setSamples] = useState<AudioSample[]>([]);
  const [events, setEvents] = useState<NoiseEvent[]>([]);
  const [chartData, setChartData] = useState<ChartDataPoint[]>([]);
  const [_status, setStatus] = useState<SystemStatus | null>(null);
  const [statistics, setStatistics] = useState<Statistics | null>(null);
  const [config, setConfig] = useState<Config>({});
  const [wsConnected, setWsConnected] = useState(false);
  const [notification, setNotification] = useState<{
    open: boolean;
    message: string;
    severity: 'success' | 'error' | 'warning' | 'info';
  }>({
    open: false,
    message: '',
    severity: 'info'
  });

  // Load initial data
  useEffect(() => {
    loadInitialData();
    setupWebSocket();
    
    // Set up periodic data refresh
    const interval = setInterval(() => {
      refreshData();
    }, 30000); // Refresh every 30 seconds

    return () => {
      clearInterval(interval);
      WebSocketService.disconnect();
    };
  }, [loadInitialData, setupWebSocket]);

  const loadInitialData = useCallback(async () => {
    try {
      // Load all initial data in parallel
      const [
        statusData,
        samplesData,
        eventsData,
        chartDataResponse,
        statsData,
        configData
      ] = await Promise.all([
        ApiService.getStatus(),
        ApiService.getSamples(100, 24),
        ApiService.getEvents(50, 24),
        ApiService.getChartData(24, 'hour'),
        ApiService.getStatistics(24),
        ApiService.getConfig()
      ]);

      setStatus(statusData);
      setSamples(samplesData.samples);
      setEvents(eventsData.events);
      setChartData(chartDataResponse.data);
      setStatistics(statsData);
      setConfig(configData);
      
      // Set current level from latest sample
      if (samplesData.samples.length > 0) {
        setCurrentLevel(samplesData.samples[samplesData.samples.length - 1].db);
      }
      
      // Set threshold from config
      if (configData.threshold_db) {
        setThreshold(configData.threshold_db);
      }

    } catch (error) {
      console.error('Error loading initial data:', error);
      showNotification('Failed to load initial data', 'error');
    }
  }, []);

  const refreshData = async () => {
    try {
      const [samplesData, eventsData, statsData] = await Promise.all([
        ApiService.getSamples(100, 24),
        ApiService.getEvents(50, 24),
        ApiService.getStatistics(24)
      ]);

      setSamples(samplesData.samples);
      setEvents(eventsData.events);
      setStatistics(statsData);

      if (samplesData.samples.length > 0) {
        setCurrentLevel(samplesData.samples[samplesData.samples.length - 1].db);
      }
    } catch (error) {
      console.error('Error refreshing data:', error);
    }
  };

  const setupWebSocket = useCallback(() => {
    WebSocketService.on('connected', () => {
      setWsConnected(true);
      showNotification('Real-time updates connected', 'success');
    });

    WebSocketService.on('disconnected', () => {
      setWsConnected(false);
      showNotification('Real-time updates disconnected', 'warning');
    });

    WebSocketService.on('sample_update', (data: AudioSample) => {
      setCurrentLevel(data.db);
      setSamples(prev => [...prev.slice(-99), data]); // Keep last 100 samples
    });

    WebSocketService.on('config_update', (data: Config) => {
      setConfig(prev => ({ ...prev, ...data }));
      if (data.threshold_db) {
        setThreshold(data.threshold_db);
      }
      showNotification('Configuration updated', 'info');
    });

    WebSocketService.on('error', () => {
      setWsConnected(false);
    });

    WebSocketService.connect();
  }, []);

  const showNotification = (message: string, severity: 'success' | 'error' | 'warning' | 'info') => {
    setNotification({
      open: true,
      message,
      severity
    });
  };

  const handleCloseNotification = () => {
    setNotification(prev => ({ ...prev, open: false }));
  };

  const handleConfigUpdate = (newConfig: Config) => {
    setConfig(newConfig);
    if (newConfig.threshold_db) {
      setThreshold(newConfig.threshold_db);
    }
  };

  const getActiveEventsCount = () => {
    const now = Date.now() / 1000;
    return events.filter(event => 
      event.start_ts > now - 3600 && // Last hour
      event.max_db > threshold
    ).length;
  };

  return (
    <Box sx={{ flexGrow: 1 }}>
      <AppBar position="static">
        <Toolbar>
          <Typography variant="h6" component="div" sx={{ flexGrow: 1 }}>
            NoiseGuard Dashboard
          </Typography>
          <IconButton color="inherit">
            <Badge badgeContent={getActiveEventsCount()} color="error">
              <NotificationsIcon />
            </Badge>
          </IconButton>
          <Box sx={{ ml: 2, display: 'flex', alignItems: 'center' }}>
            <Box
              sx={{
                width: 12,
                height: 12,
                borderRadius: '50%',
                backgroundColor: wsConnected ? '#4CAF50' : '#F44336',
                mr: 1
              }}
            />
            <Typography variant="body2">
              {wsConnected ? 'Connected' : 'Disconnected'}
            </Typography>
          </Box>
        </Toolbar>
      </AppBar>

      <Tabs
        value={tabValue}
        onChange={(_, newValue) => setTabValue(newValue)}
        sx={{ borderBottom: 1, borderColor: 'divider' }}
      >
        <Tab icon={<DashboardIcon />} label="Dashboard" />
        <Tab icon={<ReportsIcon />} label="Reports" />
        <Tab icon={<SettingsIcon />} label="Settings" />
      </Tabs>

      <TabPanel value={tabValue} index={0}>
        <Container maxWidth="xl">
          <Grid container spacing={3}>
            {/* Current Level Gauge */}
            <Grid item xs={12} md={4}>
              <NoiseGauge 
                currentLevel={currentLevel}
                threshold={threshold}
                maxLevel={120}
              />
            </Grid>

            {/* Statistics Cards */}
            <Grid item xs={12} md={8}>
              <Grid container spacing={2}>
                <Grid item xs={6} sm={3}>
                  <Paper sx={{ p: 2, textAlign: 'center' }}>
                    <Typography variant="h4" color="primary">
                      {statistics?.samples.total_samples?.toLocaleString() || '0'}
                    </Typography>
                    <Typography variant="body2" color="textSecondary">
                      Total Samples (24h)
                    </Typography>
                  </Paper>
                </Grid>
                <Grid item xs={6} sm={3}>
                  <Paper sx={{ p: 2, textAlign: 'center' }}>
                    <Typography variant="h4" color="secondary">
                      {statistics?.events.total_events || '0'}
                    </Typography>
                    <Typography variant="body2" color="textSecondary">
                      Events (24h)
                    </Typography>
                  </Paper>
                </Grid>
                <Grid item xs={6} sm={3}>
                  <Paper sx={{ p: 2, textAlign: 'center' }}>
                    <Typography variant="h4" color="warning.main">
                      {statistics?.samples.avg_db?.toFixed(1) || '0.0'} dB
                    </Typography>
                    <Typography variant="body2" color="textSecondary">
                      Average Level
                    </Typography>
                  </Paper>
                </Grid>
                <Grid item xs={6} sm={3}>
                  <Paper sx={{ p: 2, textAlign: 'center' }}>
                    <Typography variant="h4" color="error.main">
                      {statistics?.samples.max_db?.toFixed(1) || '0.0'} dB
                    </Typography>
                    <Typography variant="body2" color="textSecondary">
                      Peak Level
                    </Typography>
                  </Paper>
                </Grid>
              </Grid>
            </Grid>

            {/* Noise Level Chart */}
            <Grid item xs={12}>
              <NoiseChart 
                data={chartData}
                threshold={threshold}
                title="Noise Level Timeline (24 Hours)"
              />
            </Grid>

            {/* Events List */}
            <Grid item xs={12}>
              <EventsList 
                events={events}
                title="Recent Noise Events"
              />
            </Grid>
          </Grid>
        </Container>
      </TabPanel>

      <TabPanel value={tabValue} index={1}>
        <Container maxWidth="xl">
          <Typography variant="h4" gutterBottom>
            Reports & Analytics
          </Typography>
          <Typography variant="body1" color="textSecondary">
            Report generation features will be available here.
            Use the Python reporter for generating detailed PDF/HTML reports.
          </Typography>
        </Container>
      </TabPanel>

      <TabPanel value={tabValue} index={2}>
        <Container maxWidth="xl">
          <ConfigPanel 
            config={config}
            onConfigUpdate={handleConfigUpdate}
          />
        </Container>
      </TabPanel>

      <Snackbar
        open={notification.open}
        autoHideDuration={6000}
        onClose={handleCloseNotification}
        anchorOrigin={{ vertical: 'bottom', horizontal: 'right' }}
      >
        <Alert 
          onClose={handleCloseNotification} 
          severity={notification.severity}
          sx={{ width: '100%' }}
        >
          {notification.message}
        </Alert>
      </Snackbar>
    </Box>
  );
};

export default App;
