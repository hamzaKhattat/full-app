import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  TextField, FormControl, InputLabel, Select, MenuItem, IconButton, Chip,
  Alert, CircularProgress, Grid, Switch, FormControlLabel
} from '@mui/material';
import { Add, Edit, Delete, Refresh, Visibility } from '@mui/icons-material';
import api from '../services/api';

function Providers() {
  const [providers, setProviders] = useState([]);
  const [loading, setLoading] = useState(true);
  const [dialogOpen, setDialogOpen] = useState(false);
  const [detailsDialogOpen, setDetailsDialogOpen] = useState(false);
  const [selectedProvider, setSelectedProvider] = useState(null);
  const [providerDetails, setProviderDetails] = useState('');
  const [editProvider, setEditProvider] = useState(null);
  const [formData, setFormData] = useState({
    name: '', host: '', port: 5060, role: 'origin', 
    capacity: 100, authType: 'ip', authData: '', 
    codecs: 'PCMU,PCMA,G729', tls: false
  });
  const [error, setError] = useState('');

  useEffect(() => {
    fetchProviders();
  }, []);

  const fetchProviders = async () => {
    try {
      setError('');
      const response = await api.get('/providers');
      setProviders(response.data);
    } catch (error) {
      setError('Failed to fetch providers: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const handleSave = async () => {
    try {
      setError('');
      if (editProvider) {
        await api.put(`/providers/${editProvider.name}`, formData);
      } else {
        await api.post('/providers', formData);
      }
      setDialogOpen(false);
      fetchProviders();
      resetForm();
    } catch (error) {
      setError('Failed to save provider: ' + error.response?.data?.error);
    }
  };

  const handleDelete = async (name) => {
    if (window.confirm(`Are you sure you want to delete provider "${name}"?`)) {
      try {
        setError('');
        await api.delete(`/providers/${name}`);
        fetchProviders();
      } catch (error) {
        setError('Failed to delete provider: ' + error.response?.data?.error);
      }
    }
  };

  const showDetails = async (name) => {
    try {
      const response = await api.get(`/providers/${name}`);
      setProviderDetails(response.data.output);
      setSelectedProvider(name);
      setDetailsDialogOpen(true);
    } catch (error) {
      setError('Failed to get provider details');
    }
  };

  const resetForm = () => {
    setFormData({
      name: '', host: '', port: 5060, role: 'origin',
      capacity: 100, authType: 'ip', authData: '', 
      codecs: 'PCMU,PCMA,G729', tls: false
    });
    setEditProvider(null);
  };

  const openEditDialog = (provider = null) => {
    if (provider) {
      setEditProvider(provider);
      setFormData({
        name: provider.name,
        host: provider.host || '',
        port: provider.port || 5060,
        role: provider.role || 'origin',
        capacity: provider.capacity || 100,
        authType: provider.auth_type || 'ip',
        authData: provider.auth_data || '',
        codecs: provider.codecs || 'PCMU,PCMA,G729',
        tls: provider.use_tls || false
      });
    } else {
      resetForm();
    }
    setDialogOpen(true);
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Provider Management</Typography>
        <Box>
          <Button startIcon={<Refresh />} onClick={fetchProviders} sx={{ mr: 1 }}>
            Refresh
          </Button>
          <Button variant="contained" startIcon={<Add />} onClick={() => openEditDialog()}>
            Add Provider
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      <TableContainer component={Paper}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>Name</TableCell>
              <TableCell>Host</TableCell>
              <TableCell>Role</TableCell>
              <TableCell>Capacity</TableCell>
              <TableCell>Auth Type</TableCell>
              <TableCell>Codecs</TableCell>
              <TableCell>Status</TableCell>
              <TableCell>Actions</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {providers.length === 0 ? (
              <TableRow>
                <TableCell colSpan={8} align="center">
                  No providers configured. Add your first provider to get started.
                </TableCell>
              </TableRow>
            ) : (
              providers.map((provider) => (
                <TableRow key={provider.name}>
                  <TableCell>{provider.name}</TableCell>
                  <TableCell>{provider.host || 'N/A'}</TableCell>
                  <TableCell>{provider.role}</TableCell>
                  <TableCell>{provider.capacity}</TableCell>
                  <TableCell>{provider.auth_type}</TableCell>
                  <TableCell>{provider.codecs}</TableCell>
                  <TableCell>
                    <Chip 
                      label={provider.active ? 'Active' : 'Inactive'} 
                      color={provider.active ? 'success' : 'error'} 
                      size="small" 
                    />
                  </TableCell>
                  <TableCell>
                    <IconButton size="small" onClick={() => showDetails(provider.name)}>
                      <Visibility />
                    </IconButton>
                    <IconButton size="small" onClick={() => openEditDialog(provider)}>
                      <Edit />
                    </IconButton>
                    <IconButton size="small" onClick={() => handleDelete(provider.name)}>
                      <Delete />
                    </IconButton>
                  </TableCell>
                </TableRow>
              ))
            )}
          </TableBody>
        </Table>
      </TableContainer>

      {/* Add/Edit Dialog */}
      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)} maxWidth="md" fullWidth>
        <DialogTitle>{editProvider ? 'Edit Provider' : 'Add Provider'}</DialogTitle>
        <DialogContent>
          <Grid container spacing={2}>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Provider Name"
                value={formData.name}
                onChange={(e) => setFormData({...formData, name: e.target.value})}
                disabled={!!editProvider}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Host/IP Address"
                value={formData.host}
                onChange={(e) => setFormData({...formData, host: e.target.value})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Port"
                type="number"
                value={formData.port}
                onChange={(e) => setFormData({...formData, port: parseInt(e.target.value)})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Role</InputLabel>
                <Select
                  value={formData.role}
                  onChange={(e) => setFormData({...formData, role: e.target.value})}
                >
                  <MenuItem value="origin">Origin (S1)</MenuItem>
                  <MenuItem value="intermediate">Intermediate (S3)</MenuItem>
                  <MenuItem value="final">Final (S4)</MenuItem>
                  
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Capacity (Max Calls)"
                type="number"
                value={formData.capacity}
                onChange={(e) => setFormData({...formData, capacity: parseInt(e.target.value)})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Authentication Type</InputLabel>
                <Select
                  value={formData.authType}
                  onChange={(e) => setFormData({...formData, authType: e.target.value})}
                >
                  <MenuItem value="ip">IP Authentication</MenuItem>
                  <MenuItem value="user">Username/Password</MenuItem>
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label={formData.authType === 'ip' ? 'IP Address' : 'Username:Password'}
                value={formData.authData}
                onChange={(e) => setFormData({...formData, authData: e.target.value})}
                helperText={formData.authType === 'ip' ? 'IP address for authentication' : 'Format: username:password'}
              />
            </Grid>
            <Grid item xs={12} md={8}>
              <TextField
                fullWidth
                margin="normal"
                label="Codecs"
                value={formData.codecs}
                onChange={(e) => setFormData({...formData, codecs: e.target.value})}
                helperText="Comma-separated list: PCMU,PCMA,G729,OPUS,G722"
              />
            </Grid>
            <Grid item xs={12} md={4}>
              <FormControlLabel
                control={
                  <Switch
                    checked={formData.tls}
                    onChange={(e) => setFormData({...formData, tls: e.target.checked})}
                  />
                }
                label="Enable TLS"
                sx={{ mt: 2 }}
              />
            </Grid>
          </Grid>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleSave} variant="contained">
            {editProvider ? 'Update' : 'Add'} Provider
          </Button>
        </DialogActions>
      </Dialog>

      {/* Details Dialog */}
      <Dialog open={detailsDialogOpen} onClose={() => setDetailsDialogOpen(false)} maxWidth="md" fullWidth>
        <DialogTitle>Provider Details: {selectedProvider}</DialogTitle>
        <DialogContent>
          <Paper sx={{ p: 2, bgcolor: 'grey.50' }}>
            <Typography variant="body2" component="pre" sx={{ whiteSpace: 'pre-wrap', fontFamily: 'monospace' }}>
              {providerDetails}
            </Typography>
          </Paper>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDetailsDialogOpen(false)}>Close</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default Providers;
