import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  TextField, FormControl, InputLabel, Select, MenuItem, IconButton, Alert,
  CircularProgress, Grid
} from '@mui/material';
import { Add, Delete, Refresh } from '@mui/icons-material';
import api from '../services/api';

function CallGenProviders() {
  const [providers, setProviders] = useState([]);
  const [loading, setLoading] = useState(true);
  const [dialogOpen, setDialogOpen] = useState(false);
  const [formData, setFormData] = useState({
    providerName: '', host: '', port: 5060, authType: 'ip',
    authUsername: '', authPassword: '', codecs: 'PCMU,PCMA,G729'
  });
  const [error, setError] = useState('');

  useEffect(() => {
    fetchProviders();
  }, []);

  const fetchProviders = async () => {
    try {
      setError('');
      const response = await api.get('/callgen/providers');
      setProviders(response.data);
    } catch (error) {
      setError('Failed to fetch CallGen providers: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const handleSave = async () => {
    try {
      setError('');
      await api.post('/callgen/providers', formData);
      setDialogOpen(false);
      fetchProviders();
      setFormData({
        providerName: '', host: '', port: 5060, authType: 'ip',
        authUsername: '', authPassword: '', codecs: 'PCMU,PCMA,G729'
      });
    } catch (error) {
      setError('Failed to save provider: ' + error.response?.data?.error);
    }
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Call Generator Providers</Typography>
        <Box>
          <Button startIcon={<Refresh />} onClick={fetchProviders} sx={{ mr: 1 }}>
            Refresh
          </Button>
          <Button variant="contained" startIcon={<Add />} onClick={() => setDialogOpen(true)}>
            Add Provider
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      <Paper sx={{ p: 2, mb: 2, bgcolor: 'info.main', color: 'white' }}>
        <Typography variant="subtitle2">Call Generator Provider Management</Typography>
        <Typography variant="body2">
          Manage SIP providers used for call generation. These are separate from router providers.
        </Typography>
      </Paper>

      <TableContainer component={Paper}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>Provider Name</TableCell>
              <TableCell>Host</TableCell>
              <TableCell>Port</TableCell>
              <TableCell>Auth Type</TableCell>
              <TableCell>Codecs</TableCell>
              <TableCell>Actions</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {providers.length === 0 ? (
              <TableRow>
                <TableCell colSpan={6} align="center">
                  No CallGen providers configured. Add providers for call generation.
                </TableCell>
              </TableRow>
            ) : (
              providers.map((provider, index) => (
                <TableRow key={provider.name || index}>
                  <TableCell>{provider.name}</TableCell>
                  <TableCell>{provider.host}</TableCell>
                  <TableCell>{provider.port}</TableCell>
                  <TableCell>{provider.auth_type}</TableCell>
                  <TableCell>{provider.codecs}</TableCell>
                  <TableCell>
                    <IconButton size="small">
                      <Delete />
                    </IconButton>
                  </TableCell>
                </TableRow>
              ))
            )}
          </TableBody>
        </Table>
      </TableContainer>

      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)} maxWidth="sm" fullWidth>
        <DialogTitle>Add CallGen Provider</DialogTitle>
        <DialogContent>
          <Grid container spacing={2}>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Provider Name"
                value={formData.providerName}
                onChange={(e) => setFormData({...formData, providerName: e.target.value})}
              />
            </Grid>
            <Grid item xs={12} md={8}>
              <TextField
                fullWidth
                margin="normal"
                label="Host/IP Address"
                value={formData.host}
                onChange={(e) => setFormData({...formData, host: e.target.value})}
              />
            </Grid>
            <Grid item xs={12} md={4}>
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
                <InputLabel>Authentication Type</InputLabel>
                <Select
                  value={formData.authType}
                  onChange={(e) => setFormData({...formData, authType: e.target.value})}
                >
                  <MenuItem value="ip">IP Authentication</MenuItem>
                  <MenuItem value="userpass">Username/Password</MenuItem>
                </Select>
              </FormControl>
            </Grid>
            {formData.authType === 'userpass' && (
              <>
                <Grid item xs={12} md={6}>
                  <TextField
                    fullWidth
                    margin="normal"
                    label="Username"
                    value={formData.authUsername}
                    onChange={(e) => setFormData({...formData, authUsername: e.target.value})}
                  />
                </Grid>
                <Grid item xs={12} md={6}>
                  <TextField
                    fullWidth
                    margin="normal"
                    label="Password"
                    type="password"
                    value={formData.authPassword}
                    onChange={(e) => setFormData({...formData, authPassword: e.target.value})}
                  />
                </Grid>
              </>
            )}
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Codecs"
                value={formData.codecs}
                onChange={(e) => setFormData({...formData, codecs: e.target.value})}
                helperText="Comma-separated list: PCMU,PCMA,G729"
              />
            </Grid>
          </Grid>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleSave} variant="contained">Add Provider</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default CallGenProviders;
