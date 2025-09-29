import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  TextField, FormControl, InputLabel, Select, MenuItem, IconButton, Chip,
  Alert, CircularProgress, Grid
} from '@mui/material';
import { Add, Delete, Refresh, PlayArrow } from '@mui/icons-material';
import api from '../services/api';

function RoutesPage() {
  const [routes, setRoutes] = useState([]);
  const [providers, setProviders] = useState([]);
  const [loading, setLoading] = useState(true);
  const [dialogOpen, setDialogOpen] = useState(false);
  const [testDialogOpen, setTestDialogOpen] = useState(false);
  const [testNumber, setTestNumber] = useState('');
  const [testResult, setTestResult] = useState('');
  const [formData, setFormData] = useState({
    name: '', pattern: '', origin: '', intermediate: '', final: '', priority: 100
  });
  const [error, setError] = useState('');

  useEffect(() => {
    fetchData();
  }, []);

  const fetchData = async () => {
    try {
      setError('');
      const [routesResponse, providersResponse] = await Promise.all([
        api.get('/routes'),
        api.get('/providers')
      ]);
      setRoutes(routesResponse.data);
      setProviders(providersResponse.data);
    } catch (error) {
      setError('Failed to fetch data: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const handleSave = async () => {
    try {
      setError('');
      await api.post('/routes', formData);
      setDialogOpen(false);
      fetchData();
      resetForm();
    } catch (error) {
      setError('Failed to save route: ' + error.response?.data?.error);
    }
  };

  const handleDelete = async (name) => {
    if (window.confirm(`Are you sure you want to delete route "${name}"?`)) {
      try {
        setError('');
        await api.delete(`/routes/${name}`);
        fetchData();
      } catch (error) {
        setError('Failed to delete route: ' + error.response?.data?.error);
      }
    }
  };

  const handleTest = async () => {
    try {
      setError('');
      const response = await api.post('/routes/test', { number: testNumber });
      setTestResult(response.data.result);
    } catch (error) {
      setTestResult('Test failed: ' + error.response?.data?.error);
    }
  };

  const resetForm = () => {
    setFormData({
      name: '', pattern: '', origin: '', intermediate: '', final: '', priority: 100
    });
  };

  const getProvidersByRole = (role) => {
    return providers.filter(p => p.role === role || p.role === 'general');
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Routing Rules</Typography>
        <Box>
          <Button startIcon={<PlayArrow />} onClick={() => setTestDialogOpen(true)} sx={{ mr: 1 }}>
            Test Route
          </Button>
          <Button startIcon={<Refresh />} onClick={fetchData} sx={{ mr: 1 }}>
            Refresh
          </Button>
          <Button variant="contained" startIcon={<Add />} onClick={() => setDialogOpen(true)}>
            Add Route
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      <Paper sx={{ p: 2, mb: 2, bgcolor: 'info.main', color: 'white' }}>
        <Typography variant="subtitle2">Module 2 Call Flow: S1 → S2 → S3 → S2 → S4</Typography>
        <Typography variant="body2">Routes define the path from Origin (S1) through Intermediate (S3) to Final (S4) providers</Typography>
      </Paper>

      <TableContainer component={Paper}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>Route Name</TableCell>
              <TableCell>Pattern</TableCell>
              <TableCell>Origin (S1)</TableCell>
              <TableCell>Intermediate (S3)</TableCell>
              <TableCell>Final (S4)</TableCell>
              <TableCell>Priority</TableCell>
              <TableCell>Actions</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {routes.length === 0 ? (
              <TableRow>
                <TableCell colSpan={7} align="center">
                  No routes configured. Add routing rules to direct calls through the system.
                </TableCell>
              </TableRow>
            ) : (
              routes.map((route, index) => (
                <TableRow key={route.name || index}>
                  <TableCell>{route.name}</TableCell>
                  <TableCell sx={{ fontFamily: 'monospace' }}>{route.pattern}</TableCell>
                  <TableCell>{route.origin}</TableCell>
                  <TableCell>{route.intermediate}</TableCell>
                  <TableCell>{route.final}</TableCell>
                  <TableCell>{route.priority}</TableCell>
                  <TableCell>
                    <IconButton size="small" onClick={() => handleDelete(route.name)}>
                      <Delete />
                    </IconButton>
                  </TableCell>
                </TableRow>
              ))
            )}
          </TableBody>
        </Table>
      </TableContainer>

      {/* Add Route Dialog */}
      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)} maxWidth="md" fullWidth>
        <DialogTitle>Add Routing Rule</DialogTitle>
        <DialogContent>
          <Grid container spacing={2}>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Route Name"
                value={formData.name}
                onChange={(e) => setFormData({...formData, name: e.target.value})}
                helperText="Unique identifier for this route"
              />
            </Grid>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Pattern (Regular Expression)"
                value={formData.pattern}
                onChange={(e) => setFormData({...formData, pattern: e.target.value})}
                helperText="e.g., ^1[2-9][0-9]{9}$ for US numbers, ^1800[0-9]{7}$ for toll-free"
                sx={{ fontFamily: 'monospace' }}
              />
            </Grid>
            <Grid item xs={12} md={4}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Origin Provider (S1)</InputLabel>
                <Select
                  value={formData.origin}
                  onChange={(e) => setFormData({...formData, origin: e.target.value})}
                >
                  {getProvidersByRole('origin').map(p => (
                    <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
                  ))}
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12} md={4}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Intermediate Provider (S3)</InputLabel>
                <Select
                  value={formData.intermediate}
                  onChange={(e) => setFormData({...formData, intermediate: e.target.value})}
                >
                  {getProvidersByRole('intermediate').map(p => (
                    <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
                  ))}
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12} md={4}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Final Provider (S4)</InputLabel>
                <Select
                  value={formData.final}
                  onChange={(e) => setFormData({...formData, final: e.target.value})}
                >
                  {getProvidersByRole('final').map(p => (
                    <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
                  ))}
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Priority"
                type="number"
                value={formData.priority}
                onChange={(e) => setFormData({...formData, priority: parseInt(e.target.value)})}
                helperText="Higher numbers = higher priority (processed first)"
              />
            </Grid>
          </Grid>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleSave} variant="contained">Add Route</Button>
        </DialogActions>
      </Dialog>

      {/* Test Route Dialog */}
      <Dialog open={testDialogOpen} onClose={() => setTestDialogOpen(false)}>
        <DialogTitle>Test Route Matching</DialogTitle>
        <DialogContent>
          <TextField
            fullWidth
            margin="normal"
            label="Phone Number to Test"
            value={testNumber}
            onChange={(e) => setTestNumber(e.target.value)}
            placeholder="e.g., 12125551234"
          />
          {testResult && (
            <Paper sx={{ mt: 2, p: 2, bgcolor: 'grey.50' }}>
              <Typography variant="body2" component="pre" sx={{ whiteSpace: 'pre-wrap', fontFamily: 'monospace' }}>
                {testResult}
              </Typography>
            </Paper>
          )}
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setTestDialogOpen(false)}>Close</Button>
          <Button onClick={handleTest} variant="contained">Test</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default RoutesPage;
