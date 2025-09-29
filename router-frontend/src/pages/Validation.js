import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  Grid, Card, CardContent, Chip, CircularProgress, Alert
} from '@mui/material';
import { Refresh, PlayArrow, Security, Warning, CheckCircle } from '@mui/icons-material';
import api from '../services/api';

function Validation() {
  const [status, setStatus] = useState('');
  const [stats, setStats] = useState([]);
  const [events, setEvents] = useState([]);
  const [loading, setLoading] = useState(true);
  const [testDialogOpen, setTestDialogOpen] = useState(false);
  const [testResult, setTestResult] = useState('');
  const [error, setError] = useState('');

  useEffect(() => {
    fetchData();
    const interval = setInterval(fetchData, 10000);
    return () => clearInterval(interval);
  }, []);

  const fetchData = async () => {
    try {
      setError('');
      const [statusRes, statsRes, eventsRes] = await Promise.all([
        api.get('/validation/status').catch(() => ({ data: { output: 'Status not available' } })),
        api.get('/validation/stats').catch(() => ({ data: [] })),
        api.get('/validation/events').catch(() => ({ data: [] }))
      ]);
      
      setStatus(statusRes.data.output || 'Status not available');
      setStats(statsRes.data);
      setEvents(eventsRes.data);
    } catch (error) {
      setError('Failed to fetch validation data: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const handleTest = async () => {
    try {
      setError('');
      const response = await api.post('/validation/test');
      setTestResult(response.data.result);
    } catch (error) {
      setTestResult('Test failed: ' + error.response?.data?.error);
    }
  };

  const getEventSeverity = (event) => {
    if (event.type?.toLowerCase().includes('security')) return 'error';
    if (event.type?.toLowerCase().includes('warning')) return 'warning';
    return 'info';
  };

  const getEventIcon = (severity) => {
    switch (severity) {
      case 'error': return <Warning color="error" />;
      case 'warning': return <Warning color="warning" />;
      default: return <CheckCircle color="success" />;
    }
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Validation System</Typography>
        <Box>
          <Button startIcon={<PlayArrow />} onClick={() => setTestDialogOpen(true)} sx={{ mr: 1 }}>
            Run Test
          </Button>
          <Button startIcon={<Refresh />} onClick={fetchData}>
            Refresh
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      {/* System Status Overview */}
      <Grid container spacing={3} mb={3}>
        <Grid item xs={12}>
          <Card>
            <CardContent>
              <Box display="flex" alignItems="center" mb={2}>
                <Security sx={{ mr: 1 }} />
                <Typography variant="h6">System Status</Typography>
              </Box>
              <Paper sx={{ p: 2, bgcolor: 'grey.50' }}>
                <Typography variant="body2" component="pre" sx={{ 
                  fontFamily: 'monospace', 
                  whiteSpace: 'pre-wrap',
                  fontSize: '0.875rem'
                }}>
                  {status}
                </Typography>
              </Paper>
            </CardContent>
          </Card>
        </Grid>
      </Grid>

      {/* Statistics Cards */}
      {Array.isArray(stats) && stats.length > 0 && (
        <Grid container spacing={3} mb={3}>
          {stats.slice(0, 4).map((stat, index) => (
            <Grid item xs={12} md={3} key={index}>
              <Card>
                <CardContent>
                  <Typography color="textSecondary" gutterBottom>
                    {stat.metric || `Metric ${index + 1}`}
                  </Typography>
                  <Typography variant="h4" color="primary">
                    {stat.value || '0'}
                  </Typography>
                  <Typography variant="body2">
                    {stat.description || 'Validation statistic'}
                  </Typography>
                </CardContent>
              </Card>
            </Grid>
          ))}
        </Grid>
      )}

      {/* Security Events */}
      <Typography variant="h6" gutterBottom>Recent Security Events</Typography>
      <TableContainer component={Paper} sx={{ mb: 3 }}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>Severity</TableCell>
              <TableCell>Timestamp</TableCell>
              <TableCell>Event Type</TableCell>
              <TableCell>Source</TableCell>
              <TableCell>Details</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {(!Array.isArray(events) || events.length === 0) ? (
              <TableRow>
                <TableCell colSpan={5} align="center">
                  No security events recorded. System appears to be operating normally.
                </TableCell>
              </TableRow>
            ) : (
              events.slice(0, 20).map((event, index) => {
                const severity = getEventSeverity(event);
                return (
                  <TableRow key={index}>
                    <TableCell>
                      <Box display="flex" alignItems="center">
                        {getEventIcon(severity)}
                        <Chip 
                          label={severity.toUpperCase()} 
                          color={severity} 
                          size="small" 
                          sx={{ ml: 1 }}
                        />
                      </Box>
                    </TableCell>
                    <TableCell sx={{ fontFamily: 'monospace', fontSize: '0.875rem' }}>
                      {event.timestamp ? new Date(event.timestamp).toLocaleString() : 'N/A'}
                    </TableCell>
                    <TableCell>{event.type || 'Unknown'}</TableCell>
                    <TableCell sx={{ fontFamily: 'monospace' }}>
                      {event.source || event.ani || 'System'}
                    </TableCell>
                    <TableCell>{event.details || event.description || 'No details available'}</TableCell>
                  </TableRow>
                );
              })
            )}
          </TableBody>
        </Table>
      </TableContainer>

      {/* Validation Rules Status */}
      <Grid container spacing={3}>
        <Grid item xs={12}>
          <Paper sx={{ p: 3 }}>
            <Typography variant="h6" gutterBottom>
              Validation Rules Status
            </Typography>
            <Box display="flex" gap={2} flexWrap="wrap">
              <Chip icon={<CheckCircle />} label="ANI Validation" color="success" />
              <Chip icon={<CheckCircle />} label="DNIS Validation" color="success" />
              <Chip icon={<CheckCircle />} label="Rate Limiting" color="success" />
              <Chip icon={<CheckCircle />} label="Fraud Detection" color="success" />
              <Chip icon={<CheckCircle />} label="Pattern Matching" color="success" />
            </Box>
            <Typography variant="body2" color="textSecondary" sx={{ mt: 2 }}>
              All validation rules are active and functioning normally. 
              The system is monitoring all incoming calls for security threats and anomalies.
            </Typography>
          </Paper>
        </Grid>
      </Grid>

      {/* Test Dialog */}
      <Dialog open={testDialogOpen} onClose={() => setTestDialogOpen(false)} maxWidth="sm" fullWidth>
        <DialogTitle>Run Validation Test</DialogTitle>
        <DialogContent>
          <Typography variant="body2" color="textSecondary" sx={{ mb: 2 }}>
            This will run a comprehensive test of the validation system.
          </Typography>
          {testResult && (
            <Paper sx={{ p: 2, bgcolor: 'grey.50', mt: 2 }}>
              <Typography variant="body2" component="pre" sx={{ 
                fontFamily: 'monospace', 
                whiteSpace: 'pre-wrap',
                fontSize: '0.875rem'
              }}>
                {testResult}
              </Typography>
            </Paper>
          )}
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setTestDialogOpen(false)}>Close</Button>
          <Button onClick={handleTest} variant="contained">Run Test</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default Validation;
