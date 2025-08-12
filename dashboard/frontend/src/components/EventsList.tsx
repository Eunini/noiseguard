import React, { useState } from 'react';
import {
  Table,
  TableBody,
  TableCell,
  TableContainer,
  TableHead,
  TableRow,
  Paper,
  Chip,
  Typography,
  Box,
  Pagination,
  FormControl,
  InputLabel,
  Select,
  MenuItem
} from '@mui/material';
import { format } from 'date-fns';
import { NoiseEvent } from '../types';

interface EventsListProps {
  events: NoiseEvent[];
  title?: string;
}

const EventsList: React.FC<EventsListProps> = ({ 
  events, 
  title = "Recent Noise Events" 
}) => {
  const [page, setPage] = useState(1);
  const [rowsPerPage, setRowsPerPage] = useState(10);
  const [sortBy, setSortBy] = useState('start_ts');
  const [sortOrder, setSortOrder] = useState<'asc' | 'desc'>('desc');

  const formatTimestamp = (timestamp: number) => {
    try {
      return format(new Date(timestamp * 1000), 'MMM dd, yyyy HH:mm:ss');
    } catch (error) {
      return 'Invalid Date';
    }
  };

  const formatDuration = (durationMs: number) => {
    const seconds = Math.floor(durationMs / 1000);
    const minutes = Math.floor(seconds / 60);
    const remainingSeconds = seconds % 60;
    
    if (minutes > 0) {
      return `${minutes}m ${remainingSeconds}s`;
    }
    return `${remainingSeconds}s`;
  };

  const getSeverityColor = (maxDb: number) => {
    if (maxDb >= 90) return 'error';
    if (maxDb >= 75) return 'warning';
    return 'info';
  };

  const sortedEvents = [...events].sort((a, b) => {
    const aValue = a[sortBy as keyof NoiseEvent];
    const bValue = b[sortBy as keyof NoiseEvent];
    
    if (sortOrder === 'asc') {
      return aValue > bValue ? 1 : -1;
    }
    return aValue < bValue ? 1 : -1;
  });

  const paginatedEvents = sortedEvents.slice(
    (page - 1) * rowsPerPage,
    page * rowsPerPage
  );

  const totalPages = Math.ceil(events.length / rowsPerPage);

  return (
    <Paper sx={{ p: 2, height: '100%' }}>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={2}>
        <Typography variant="h6" component="h2">
          {title} ({events.length})
        </Typography>
        <Box display="flex" gap={2}>
          <FormControl size="small" sx={{ minWidth: 120 }}>
            <InputLabel>Sort By</InputLabel>
            <Select
              value={sortBy}
              label="Sort By"
              onChange={(e) => setSortBy(e.target.value)}
            >
              <MenuItem value="start_ts">Start Time</MenuItem>
              <MenuItem value="max_db">Max dB</MenuItem>
              <MenuItem value="duration_ms">Duration</MenuItem>
            </Select>
          </FormControl>
          
          <FormControl size="small" sx={{ minWidth: 100 }}>
            <InputLabel>Order</InputLabel>
            <Select
              value={sortOrder}
              label="Order"
              onChange={(e) => setSortOrder(e.target.value as 'asc' | 'desc')}
            >
              <MenuItem value="desc">Newest</MenuItem>
              <MenuItem value="asc">Oldest</MenuItem>
            </Select>
          </FormControl>
          
          <FormControl size="small" sx={{ minWidth: 100 }}>
            <InputLabel>Per Page</InputLabel>
            <Select
              value={rowsPerPage}
              label="Per Page"
              onChange={(e) => {
                setRowsPerPage(e.target.value as number);
                setPage(1);
              }}
            >
              <MenuItem value={5}>5</MenuItem>
              <MenuItem value={10}>10</MenuItem>
              <MenuItem value={25}>25</MenuItem>
              <MenuItem value={50}>50</MenuItem>
            </Select>
          </FormControl>
        </Box>
      </Box>

      <TableContainer sx={{ maxHeight: 400 }}>
        <Table stickyHeader size="small">
          <TableHead>
            <TableRow>
              <TableCell>Start Time</TableCell>
              <TableCell>Duration</TableCell>
              <TableCell align="right">Max dB</TableCell>
              <TableCell align="right">Avg dB</TableCell>
              <TableCell align="center">Severity</TableCell>
              <TableCell align="center">Notified</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {paginatedEvents.map((event) => (
              <TableRow key={event.id} hover>
                <TableCell>
                  {formatTimestamp(event.start_ts)}
                </TableCell>
                <TableCell>
                  {formatDuration(event.duration_ms)}
                </TableCell>
                <TableCell align="right">
                  <strong>{event.max_db.toFixed(1)} dB</strong>
                </TableCell>
                <TableCell align="right">
                  {event.avg_db.toFixed(1)} dB
                </TableCell>
                <TableCell align="center">
                  <Chip
                    label={
                      event.max_db >= 90 ? 'High' :
                      event.max_db >= 75 ? 'Medium' : 'Low'
                    }
                    color={getSeverityColor(event.max_db)}
                    size="small"
                  />
                </TableCell>
                <TableCell align="center">
                  <Chip
                    label={event.notified ? 'Yes' : 'No'}
                    color={event.notified ? 'success' : 'default'}
                    size="small"
                    variant={event.notified ? 'filled' : 'outlined'}
                  />
                </TableCell>
              </TableRow>
            ))}
          </TableBody>
        </Table>
      </TableContainer>

      {totalPages > 1 && (
        <Box display="flex" justifyContent="center" mt={2}>
          <Pagination
            count={totalPages}
            page={page}
            onChange={(_, newPage) => setPage(newPage)}
            color="primary"
          />
        </Box>
      )}

      {events.length === 0 && (
        <Box 
          display="flex" 
          justifyContent="center" 
          alignItems="center" 
          height={200}
        >
          <Typography variant="body1" color="textSecondary">
            No events recorded yet
          </Typography>
        </Box>
      )}
    </Paper>
  );
};

export default EventsList;
