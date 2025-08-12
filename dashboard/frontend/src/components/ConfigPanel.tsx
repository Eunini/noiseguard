import React, { useState, useEffect } from 'react';
import {
  Card,
  CardContent,
  Typography,
  Grid,
  Box,
  TextField,
  Button,
  Switch,
  FormControlLabel,
  Alert,
  Divider,
  InputAdornment
} from '@mui/material';
import { Save as SaveIcon, Refresh as RefreshIcon } from '@mui/icons-material';
import { Config } from '../types';
import ApiService from '../services/api';

interface ConfigPanelProps {
  config: Config;
  onConfigUpdate: (newConfig: Config) => void;
}

const ConfigPanel: React.FC<ConfigPanelProps> = ({ config, onConfigUpdate }) => {
  const [localConfig, setLocalConfig] = useState<Config>(config);
  const [saving, setSaving] = useState(false);
  const [message, setMessage] = useState<{ type: 'success' | 'error'; text: string } | null>(null);

  useEffect(() => {
    setLocalConfig(config);
  }, [config]);

  const handleChange = (key: string, value: any) => {
    setLocalConfig(prev => ({
      ...prev,
      [key]: value
    }));
  };

  const handleSave = async () => {
    setSaving(true);
    setMessage(null);

    try {
      await ApiService.updateConfig(localConfig);
      onConfigUpdate(localConfig);
      setMessage({ type: 'success', text: 'Configuration updated successfully!' });
    } catch (error) {
      console.error('Error updating config:', error);
      setMessage({ type: 'error', text: 'Failed to update configuration. Please try again.' });
    } finally {
      setSaving(false);
    }
  };

  const handleReset = () => {
    setLocalConfig(config);
    setMessage(null);
  };

  return (
    <Card>
      <CardContent>
        <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
          <Typography variant="h6" component="h2">
            System Configuration
          </Typography>
          <Box>
            <Button
              startIcon={<RefreshIcon />}
              onClick={handleReset}
              sx={{ mr: 1 }}
              disabled={saving}
            >
              Reset
            </Button>
            <Button
              variant="contained"
              startIcon={<SaveIcon />}
              onClick={handleSave}
              disabled={saving}
            >
              {saving ? 'Saving...' : 'Save'}
            </Button>
          </Box>
        </Box>

        {message && (
          <Alert severity={message.type} sx={{ mb: 2 }}>
            {message.text}
          </Alert>
        )}

        <Grid container spacing={3}>
          {/* Audio Settings */}
          <Grid item xs={12}>
            <Typography variant="h6" gutterBottom>
              Audio Settings
            </Typography>
            <Divider sx={{ mb: 2 }} />
          </Grid>

          <Grid item xs={12} sm={6}>
            <TextField
              fullWidth
              label="Noise Threshold"
              type="number"
              value={localConfig.threshold_db || 65}
              onChange={(e) => handleChange('threshold_db', parseFloat(e.target.value))}
              InputProps={{
                endAdornment: <InputAdornment position="end">dB</InputAdornment>,
              }}
              helperText="Noise level above which events are triggered"
            />
          </Grid>

          <Grid item xs={12} sm={6}>
            <TextField
              fullWidth
              label="Sample Rate"
              type="number"
              value={localConfig.sample_rate || 44100}
              onChange={(e) => handleChange('sample_rate', parseInt(e.target.value))}
              InputProps={{
                endAdornment: <InputAdornment position="end">Hz</InputAdornment>,
              }}
              helperText="Audio sampling rate"
            />
          </Grid>

          {/* Data Management */}
          <Grid item xs={12}>
            <Typography variant="h6" gutterBottom sx={{ mt: 2 }}>
              Data Management
            </Typography>
            <Divider sx={{ mb: 2 }} />
          </Grid>

          <Grid item xs={12} sm={6}>
            <TextField
              fullWidth
              label="Data Retention Period"
              type="number"
              value={localConfig.data_retention_days || 30}
              onChange={(e) => handleChange('data_retention_days', parseInt(e.target.value))}
              InputProps={{
                endAdornment: <InputAdornment position="end">days</InputAdornment>,
              }}
              helperText="How long to keep historical data"
            />
          </Grid>

          {/* Alert Settings */}
          <Grid item xs={12}>
            <Typography variant="h6" gutterBottom sx={{ mt: 2 }}>
              Alert Settings
            </Typography>
            <Divider sx={{ mb: 2 }} />
          </Grid>

          <Grid item xs={12}>
            <FormControlLabel
              control={
                <Switch
                  checked={localConfig.enable_email_alerts || false}
                  onChange={(e) => handleChange('enable_email_alerts', e.target.checked)}
                />
              }
              label="Enable Email Alerts"
            />
          </Grid>

          {localConfig.enable_email_alerts && (
            <>
              <Grid item xs={12} sm={6}>
                <TextField
                  fullWidth
                  label="SMTP Server"
                  value={localConfig.email_smtp_server || ''}
                  onChange={(e) => handleChange('email_smtp_server', e.target.value)}
                  helperText="Email server hostname"
                />
              </Grid>

              <Grid item xs={12} sm={6}>
                <TextField
                  fullWidth
                  label="SMTP Port"
                  type="number"
                  value={localConfig.email_smtp_port || 587}
                  onChange={(e) => handleChange('email_smtp_port', parseInt(e.target.value))}
                  helperText="Email server port"
                />
              </Grid>

              <Grid item xs={12} sm={6}>
                <TextField
                  fullWidth
                  label="Email Username"
                  value={localConfig.email_username || ''}
                  onChange={(e) => handleChange('email_username', e.target.value)}
                  helperText="SMTP authentication username"
                />
              </Grid>

              <Grid item xs={12} sm={6}>
                <TextField
                  fullWidth
                  label="Email Password"
                  type="password"
                  value={localConfig.email_password || ''}
                  onChange={(e) => handleChange('email_password', e.target.value)}
                  helperText="SMTP authentication password"
                />
              </Grid>

              <Grid item xs={12}>
                <TextField
                  fullWidth
                  label="Alert Recipients"
                  value={localConfig.email_to || ''}
                  onChange={(e) => handleChange('email_to', e.target.value)}
                  helperText="Comma-separated list of email addresses"
                  placeholder="admin@example.com, alerts@company.com"
                />
              </Grid>
            </>
          )}

          {/* System Information */}
          <Grid item xs={12}>
            <Typography variant="h6" gutterBottom sx={{ mt: 2 }}>
              System Information
            </Typography>
            <Divider sx={{ mb: 2 }} />
          </Grid>

          <Grid item xs={12} sm={6}>
            <TextField
              fullWidth
              label="API Port"
              type="number"
              value={localConfig.api_port || 8080}
              onChange={(e) => handleChange('api_port', parseInt(e.target.value))}
              helperText="REST API server port"
            />
          </Grid>

          <Grid item xs={12} sm={6}>
            <TextField
              fullWidth
              label="WebSocket Port"
              type="number"
              value={localConfig.websocket_port || 8081}
              onChange={(e) => handleChange('websocket_port', parseInt(e.target.value))}
              helperText="WebSocket server port"
            />
          </Grid>
        </Grid>
      </CardContent>
    </Card>
  );
};

export default ConfigPanel;
