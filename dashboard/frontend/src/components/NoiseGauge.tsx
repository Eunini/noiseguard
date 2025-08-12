import React from 'react';
import GaugeComponent from 'react-gauge-component';
import { Card, CardContent, Typography, Box } from '@mui/material';

interface NoiseGaugeProps {
  currentLevel: number;
  threshold: number;
  maxLevel?: number;
}

const NoiseGauge: React.FC<NoiseGaugeProps> = ({ 
  currentLevel, 
  threshold, 
  maxLevel = 120 
}) => {
  return (
    <Card sx={{ height: '100%' }}>
      <CardContent>
        <Typography variant="h6" component="h2" gutterBottom align="center">
          Current Noise Level
        </Typography>
        <Box display="flex" justifyContent="center" alignItems="center" height={300}>
          <GaugeComponent
            type="semicircle"
            arc={{
              nbSubArcs: 150,
              colorArray: ['#4CAF50', '#FF9800', '#F44336'],
              width: 0.3,
              padding: 0.003
            }}
            pointer={{
              color: '#345243',
              length: 0.80,
              width: 15,
            }}
            labels={{
              valueLabel: {
                formatTextValue: (value: number) => `${value.toFixed(1)} dB`,
                style: { 
                  fill: '#345243',
                  fontSize: '40px'
                }
              },
              tickLabels: {
                type: 'outer',
                ticks: [
                  { value: 0 },
                  { value: 30 },
                  { value: 60 },
                  { value: 90 },
                  { value: maxLevel }
                ]
              }
            }}
            value={Math.min(Math.max(currentLevel, 0), maxLevel)}
            minValue={0}
            maxValue={maxLevel}
          />
        </Box>
        <Box display="flex" justifyContent="space-between" mt={2}>
          <Typography variant="body2" color="textSecondary">
            Threshold: {threshold.toFixed(1)} dB
          </Typography>
          <Typography 
            variant="body2" 
            sx={{ 
              color: currentLevel > threshold ? '#F44336' : '#4CAF50',
              fontWeight: 'bold'
            }}
          >
            {currentLevel > threshold ? 'ALERT' : 'NORMAL'}
          </Typography>
        </Box>
      </CardContent>
    </Card>
  );
};

export default NoiseGauge;
