import React, { useState } from 'react';
import {
  LineChart,
  Line,
  XAxis,
  YAxis,
  CartesianGrid,
  Tooltip,
  Legend,
  ResponsiveContainer,
  ReferenceLine
} from 'recharts';
import { Card, CardContent, Typography, Box, FormControl, InputLabel, Select, MenuItem } from '@mui/material';
import { format } from 'date-fns';
import { ChartDataPoint } from '../types';

interface NoiseChartProps {
  data: ChartDataPoint[];
  threshold?: number;
  title?: string;
}

const NoiseChart: React.FC<NoiseChartProps> = ({ 
  data, 
  threshold = 65, 
  title = "Noise Level Timeline" 
}) => {
  const [timeRange, setTimeRange] = useState('24h');

  const formatXAxisLabel = (tickItem: string) => {
    try {
      const date = new Date(tickItem);
      return format(date, timeRange === '24h' ? 'HH:mm' : 'MM/dd');
    } catch (error) {
      return tickItem;
    }
  };

  const formatTooltipLabel = (label: string) => {
    try {
      const date = new Date(label);
      return format(date, 'MMM dd, yyyy HH:mm');
    } catch (error) {
      return label;
    }
  };

  return (
    <Card sx={{ height: '100%' }}>
      <CardContent>
        <Box display="flex" justifyContent="space-between" alignItems="center" mb={2}>
          <Typography variant="h6" component="h2">
            {title}
          </Typography>
          <FormControl size="small" sx={{ minWidth: 120 }}>
            <InputLabel>Time Range</InputLabel>
            <Select
              value={timeRange}
              label="Time Range"
              onChange={(e) => setTimeRange(e.target.value)}
            >
              <MenuItem value="24h">24 Hours</MenuItem>
              <MenuItem value="7d">7 Days</MenuItem>
              <MenuItem value="30d">30 Days</MenuItem>
            </Select>
          </FormControl>
        </Box>
        
        <Box height={400}>
          <ResponsiveContainer width="100%" height="100%">
            <LineChart data={data} margin={{ top: 5, right: 30, left: 20, bottom: 5 }}>
              <CartesianGrid strokeDasharray="3 3" />
              <XAxis 
                dataKey="time_group"
                tickFormatter={formatXAxisLabel}
                angle={-45}
                textAnchor="end"
                height={60}
              />
              <YAxis 
                domain={['dataMin - 5', 'dataMax + 5']}
                label={{ value: 'Noise Level (dB)', angle: -90, position: 'insideLeft' }}
              />
              <Tooltip
                labelFormatter={formatTooltipLabel}
                formatter={(value: number, name: string) => [
                  `${value.toFixed(1)} dB`,
                  name === 'avg_db' ? 'Average' : name === 'max_db' ? 'Maximum' : 'Minimum'
                ]}
              />
              <Legend />
              
              {/* Threshold line */}
              <ReferenceLine y={threshold} stroke="red" strokeDasharray="5 5" label="Threshold" />
              
              {/* Data lines */}
              <Line 
                type="monotone" 
                dataKey="avg_db" 
                stroke="#2196F3" 
                strokeWidth={2}
                dot={false}
                name="Average dB"
              />
              <Line 
                type="monotone" 
                dataKey="max_db" 
                stroke="#F44336" 
                strokeWidth={1}
                dot={false}
                name="Maximum dB"
              />
              <Line 
                type="monotone" 
                dataKey="min_db" 
                stroke="#4CAF50" 
                strokeWidth={1}
                dot={false}
                name="Minimum dB"
              />
            </LineChart>
          </ResponsiveContainer>
        </Box>
      </CardContent>
    </Card>
  );
};

export default NoiseChart;
