import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  TextField, FormControl, InputLabel, Select, MenuItem, Chip, CircularProgress, 
  Grid, Card, CardContent, Switch, FormControlLabel
} from '@mui/material';
import { Refresh, PlayArrow, Stop, Add } from '@mui/icons-material';
import api from '../services/api';

function Calls() {
  const [activeCalls, setActiveCalls] = useState([]);
  const [providers, setProviders] = useState([]);
  const [callgenStatus, setCallgenStatus] = useState(null);
  const [loading, setLoading] = useState(true);
  const [dialogOpen, setDialogOpen] = useState(false);
  const [startDialogOpen, setStartDialogOpen] = useState(false);
  const [formData, setFormData] = useState({
    ani: '', dnis: '', provider: ''
  });
  const [callgenFormData, setCallgenFormData] = useState({
    profile: 'default',
    country: '',
    carrier: '',
    acdMin: 180,
    acdMax: 480,
    asr: 50,
    minCalls: 0,
    maxCalls: 500,
    increaseRate: 10,
    decreaseRate: 5,
    autopilot: false,
    providerB: '',
    audioFile: '',
    audioLoop: true
  });
  const [error, setError] = useState('');

  useEffect(() => {
    fetchData();
    const interval = setInterval(fetchData, 5000); // Refresh every 5 seconds
    return () => clearInterval(interval);
  }, []);

  const fetchData = async () => {
    try {
      setError('');
      const [callsResponse, providersResponse, statusResponse] = await Promise.all([
        api.get('/calls'),
        api.get('/providers'),
        api.get('/callgen/status').catch(() => ({ data: { output: 'Not available' } }))
      ]);
      
      setActiveCalls(callsResponse.data);
      setProviders(providersResponse.data);
      setCallgenStatus(statusResponse.data);
    } catch (error) {
      setError('Failed to fetch data: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const handleAddCall = async () => {
    try {
      setError('');
      await api.post('/calls', formData);
      setDialogOpen(false);
      fetchData();
      setFormData({ ani: '', dnis: '', provider: '' });
    } catch (error) {
      setError('Failed to add call: ' + error.response?.data?.error);
    }
  };

  const handleStartCallgen = async () => {
    try {
      setError('');
      await api.post('/callgen/start', callgenFormData);
      setStartDialogOpen(false);
      fetchData();
    } catch (error) {
      setError('Failed to start call generation: ' + error.response?.data?.error);
    }
  };

  const handleStopCallgen = async () => {
    try {
      setError('');
      await api.post('/callgen/stop');
      fetchData();
    } catch (error) {
      setError('Failed to stop call generation: ' + error.response?.data?.error);
    }
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Call Management</Typography>
        <Box>
          <Button startIcon={<Refresh />} onClick={fetchData} sx={{ mr: 1 }}>
            Refresh
          </Button>
          <Button startIcon={<PlayArrow />} onClick={() => setStartDialogOpen(true)} sx={{ mr: 1 }}>
            Start Generation
          </Button>
          <Button startIcon={<Stop />} onClick={handleStopCallgen} sx={{ mr: 1 }}>
            Stop Generation
          </Button>
          <Button variant="contained" startIcon={<Add />} onClick={() => setDialogOpen(true)}>
            Add Call
          </Button>
        </Box>
      </Box>

      {error && (
        <Paper sx={{ p: 2, mb: 2, bgcolor: 'error.main', color: 'white' }}>
          <Typography>{error}</Typography>
        </Paper>
      )}

      {/* Call Generation Status */}
      <Grid container spacing={3} mb={3}>
        <Grid item xs={12} md={6}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>
                Active Calls
              </Typography>
              <Typography variant="h3" color="primary">
                {activeCalls.length}
              </Typography>
              <Typography variant="body2" color="textSecondary">
                Currently active in system
              </Typography>
            </CardContent>
          </Card>
        </Grid>
        <Grid item xs={12} md={6}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>
                Call Generator Status
              </Typography>
              <Paper sx={{ p: 2, bgcolor: 'grey.50', mt: 1 }}>
                <Typography variant="body2" component="pre" sx={{ fontFamily: 'monospace', fontSize: '0.8rem' }}>
                  {callgenStatus?.output || 'Status not available'}
                </Typography>
              </Paper>
            </CardContent>
          </Card>
        </Grid>
      </Grid>

      {/* Active Calls Table */}
      <Typography variant="h6" gutterBottom>Active Calls</Typography>
      <TableContainer component={Paper}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>Call ID</TableCell>
              <TableCell>ANI (From)</TableCell>
              <TableCell>DNIS (To)</TableCell>
              <TableCell>Provider</TableCell>
              <TableCell>Status</TableCell>
              <TableCell>Duration</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {activeCalls.length === 0 ? (
              <TableRow>
                <TableCell colSpan={6} align="center">
                  No active calls. Use "Add Call" to simulate a call or "Start Generation" for automated testing.
                </TableCell>
              </TableRow>
            ) : (
              activeCalls.map((call, index) => (
                <TableRow key={call.call_id || index}>
                  <TableCell sx={{ fontFamily: 'monospace' }}>{call.call_id}</TableCell>
                  <TableCell sx={{ fontFamily: 'monospace' }}>{call.ani}</TableCell>
                  <TableCell sx={{ fontFamily: 'monospace' }}>{call.dnis}</TableCell>
                  <TableCell>{call.provider}</TableCell>
                  <TableCell>
                    <Chip 
                      label={call.status || 'active'} 
                      color="primary" 
                      size="small" 
                    />
                  </TableCell>
                  <TableCell>{call.duration || '0s'}</TableCell>
                </TableRow>
              ))
            )}
          </TableBody>
        </Table>
      </TableContainer>

      {/* Add Call Dialog */}
      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)}>
        <DialogTitle>Add Test Call</DialogTitle>
        <DialogContent>
          <TextField
            fullWidth
            margin="normal"
            label="ANI (Caller Number)"
            value={formData.ani}
            onChange={(e) => setFormData({...formData, ani: e.target.value})}
            placeholder="15551234567"
          />
          <TextField
            fullWidth
            margin="normal"
            label="DNIS (Called Number)"
            value={formData.dnis}
            onChange={(e) => setFormData({...formData, dnis: e.target.value})}
            placeholder="18005551234"
          />
          <FormControl fullWidth margin="normal">
            <InputLabel>Provider</InputLabel>
            <Select
              value={formData.provider}
              onChange={(e) => setFormData({...formData, provider: e.target.value})}
            >
              {providers.map(p => (
                <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
              ))}
            </Select>
          </FormControl>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleAddCall} variant="contained">Add Call</Button>
        </DialogActions>
      </Dialog>

     {/* Start Call Generation Dialog */}
      <Dialog open={startDialogOpen} onClose={() => setStartDialogOpen(false)} maxWidth="md" fullWidth>
        <DialogTitle>Start Call Generation</DialogTitle>
        <DialogContent>
          <Grid container spacing={2}>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Profile Name"
                value={callgenFormData.profile}
                onChange={(e) => setCallgenFormData({...callgenFormData, profile: e.target.value})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Country Filter"
                value={callgenFormData.country}
                onChange={(e) => setCallgenFormData({...callgenFormData, country: e.target.value})}
                placeholder="US, CL, BR"
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Min Call Duration (seconds)"
                type="number"
                value={callgenFormData.acdMin}
                onChange={(e) => setCallgenFormData({...callgenFormData, acdMin: parseInt(e.target.value)})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Max Call Duration (seconds)"
                type="number"
                value={callgenFormData.acdMax}
                onChange={(e) => setCallgenFormData({...callgenFormData, acdMax: parseInt(e.target.value)})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Answer Seizure Ratio (%)"
                type="number"
                value={callgenFormData.asr}
                onChange={(e) => setCallgenFormData({...callgenFormData, asr: parseFloat(e.target.value)})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Max Concurrent Calls"
                type="number"
                value={callgenFormData.maxCalls}
                onChange={(e) => setCallgenFormData({...callgenFormData, maxCalls: parseInt(e.target.value)})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Destination Provider</InputLabel>
                <Select
                  value={callgenFormData.providerB}
                  onChange={(e) => setCallgenFormData({...callgenFormData, providerB: e.target.value})}
                >
                  <MenuItem value="">Auto-select</MenuItem>
                  {providers.map(p => (
                    <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
                  ))}
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12} md={6}>
              <FormControlLabel
                control={
                  <Switch
                    checked={callgenFormData.autopilot}
                    onChange={(e) => setCallgenFormData({...callgenFormData, autopilot: e.target.checked})}
                  />
                }
                label="Enable Autopilot"
                sx={{ mt: 2 }}
              />
            </Grid>
          </Grid>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setStartDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleStartCallgen} variant="contained">Start Generation</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default Calls;
