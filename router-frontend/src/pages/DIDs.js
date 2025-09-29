import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  TextField, FormControl, InputLabel, Select, MenuItem, IconButton, Chip,
  Alert, CircularProgress, Grid
} from '@mui/material';
import { Add, Delete, Refresh } from '@mui/icons-material';
import api from '../services/api';

function DIDs() {
  const [dids, setDids] = useState([]);
  const [providers, setProviders] = useState([]);
  const [loading, setLoading] = useState(true);
  const [dialogOpen, setDialogOpen] = useState(false);
  const [filters, setFilters] = useState({ provider: '', status: '' });
  const [formData, setFormData] = useState({ did: '', country: 'US', provider: '' });
  const [error, setError] = useState('');

  useEffect(() => {
    fetchData();
  }, [filters]);

  const fetchData = async () => {
    try {
      setError('');
      const [didsResponse, providersResponse] = await Promise.all([
        api.get('/dids', { params: filters }),
        api.get('/providers')
      ]);
      setDids(didsResponse.data);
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
      await api.post('/dids', formData);
      setDialogOpen(false);
      fetchData();
      setFormData({ did: '', country: 'US', provider: '' });
    } catch (error) {
      setError('Failed to save DID: ' + error.response?.data?.error);
    }
  };

  const handleDelete = async (did) => {
    if (window.confirm(`Are you sure you want to delete DID "${did}"?`)) {
      try {
        setError('');
        await api.delete(`/dids/${did}`);
        fetchData();
      } catch (error) {
        setError('Failed to delete DID: ' + error.response?.data?.error);
      }
    }
  };

  const handleRelease = async (did) => {
    try {
      setError('');
      await api.post(`/dids/${did}/release`);
      fetchData();
    } catch (error) {
      setError('Failed to release DID: ' + error.response?.data?.error);
    }
  };

  const getStatusColor = (status) => {
    switch (status) {
      case 'available': return 'success';
      case 'in_use': return 'warning';
      default: return 'default';
    }
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">DID Management</Typography>
        <Box>
          <Button startIcon={<Refresh />} onClick={fetchData} sx={{ mr: 1 }}>
            Refresh
          </Button>
          <Button variant="contained" startIcon={<Add />} onClick={() => setDialogOpen(true)}>
            Add DID
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      {/* Filters */}
      <Paper sx={{ p: 2, mb: 2 }}>
        <Grid container spacing={2} alignItems="center">
          <Grid item xs={12} md={4}>
            <FormControl fullWidth>
              <InputLabel>Filter by Provider</InputLabel>
              <Select
                value={filters.provider}
                onChange={(e) => setFilters({...filters, provider: e.target.value})}
              >
                <MenuItem value="">All Providers</MenuItem>
                {providers.map(p => (
                  <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
                ))}
              </Select>
            </FormControl>
          </Grid>
          <Grid item xs={12} md={4}>
            <FormControl fullWidth>
              <InputLabel>Filter by Status</InputLabel>
              <Select
                value={filters.status}
                onChange={(e) => setFilters({...filters, status: e.target.value})}
              >
                <MenuItem value="">All Status</MenuItem>
                <MenuItem value="available">Available</MenuItem>
                <MenuItem value="in_use">In Use</MenuItem>
              </Select>
            </FormControl>
          </Grid>
          <Grid item xs={12} md={4}>
            <Box display="flex" gap={1}>
              <Button variant="outlined" onClick={() => setFilters({ provider: '', status: '' })}>
                Clear Filters
              </Button>
            </Box>
          </Grid>
        </Grid>
      </Paper>

      <TableContainer component={Paper}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>DID Number</TableCell>
              <TableCell>Country</TableCell>
              <TableCell>Provider</TableCell>
              <TableCell>Status</TableCell>
              <TableCell>Call ID</TableCell>
              <TableCell>Actions</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {dids.length === 0 ? (
              <TableRow>
                <TableCell colSpan={6} align="center">
                  No DIDs found. Add DIDs or adjust filters.
                </TableCell>
              </TableRow>
            ) : (
              dids.map((did, index) => (
                <TableRow key={did.number || index}>
                  <TableCell sx={{ fontFamily: 'monospace', fontWeight: 'bold' }}>
                    {did.number || did.did}
                  </TableCell>
                  <TableCell>{did.country}</TableCell>
                  <TableCell>{did.provider}</TableCell>
                  <TableCell>
                    <Chip 
                      label={did.status || 'available'} 
                      color={getStatusColor(did.status)} 
                      size="small" 
                    />
                  </TableCell>
                  <TableCell sx={{ fontFamily: 'monospace' }}>
                    {did.call_id || '-'}
                  </TableCell>
                  <TableCell>
                    {did.status === 'in_use' && (
                      <Button 
                        size="small" 
                        onClick={() => handleRelease(did.number || did.did)}
                        sx={{ mr: 1 }}
                      >
                        Release
                      </Button>
                    )}
                    <IconButton 
                      size="small" 
                      onClick={() => handleDelete(did.number || did.did)}
                    >
                      <Delete />
                    </IconButton>
                  </TableCell>
                </TableRow>
              ))
            )}
          </TableBody>
        </Table>
      </TableContainer>

      {/* Add DID Dialog */}
      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)}>
        <DialogTitle>Add DID Number</DialogTitle>
        <DialogContent>
          <TextField
            fullWidth
            margin="normal"
            label="DID Number"
            value={formData.did}
            onChange={(e) => setFormData({...formData, did: e.target.value})}
            placeholder="e.g., 18005551234"
            helperText="Enter the complete DID number"
          />
          <TextField
            fullWidth
            margin="normal"
            label="Country Code"
            value={formData.country}
            onChange={(e) => setFormData({...formData, country: e.target.value})}
            placeholder="e.g., US, UK, CL"
            helperText="2-3 letter country code"
          />
          <FormControl fullWidth margin="normal">
            <InputLabel>Assign to Provider</InputLabel>
            <Select
              value={formData.provider}
              onChange={(e) => setFormData({...formData, provider: e.target.value})}
            >
              <MenuItem value="">Auto-assign</MenuItem>
              {providers.map(p => (
                <MenuItem key={p.name} value={p.name}>{p.name}</MenuItem>
              ))}
            </Select>
          </FormControl>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleSave} variant="contained">Add DID</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default DIDs;
