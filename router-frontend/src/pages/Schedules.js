import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Table, TableBody, TableCell, TableContainer,
  TableHead, TableRow, Dialog, DialogTitle, DialogContent, DialogActions,
  TextField, FormControl, InputLabel, Select, MenuItem, Alert, CircularProgress, Grid
} from '@mui/material';
import { Add, Refresh, Schedule } from '@mui/icons-material';
import api from '../services/api';

function Schedules() {
  const [schedules, setSchedules] = useState([]);
  const [loading, setLoading] = useState(true);
  const [dialogOpen, setDialogOpen] = useState(false);
  const [formData, setFormData] = useState({
    scheduleName: '', dayType: 'weekday', startTime: '09:00', 
    endTime: '17:00', scheduleCountry: '', scheduleCarrier: ''
  });
  const [error, setError] = useState('');

  useEffect(() => {
    fetchSchedules();
  }, []);

  const fetchSchedules = async () => {
    try {
      setError('');
      const response = await api.get('/callgen/schedules');
      setSchedules(response.data);
    } catch (error) {
      setError('Failed to fetch schedules: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const handleSave = async () => {
    try {
      setError('');
      await api.post('/callgen/schedules', formData);
      setDialogOpen(false);
      fetchSchedules();
      setFormData({
        scheduleName: '', dayType: 'weekday', startTime: '09:00',
        endTime: '17:00', scheduleCountry: '', scheduleCarrier: ''
      });
    } catch (error) {
      setError('Failed to save schedule: ' + error.response?.data?.error);
    }
  };

  if (loading) return <Box display="flex" justifyContent="center" p={4}><CircularProgress /></Box>;

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Call Generation Schedules</Typography>
        <Box>
          <Button startIcon={<Refresh />} onClick={fetchSchedules} sx={{ mr: 1 }}>
            Refresh
          </Button>
          <Button variant="contained" startIcon={<Add />} onClick={() => setDialogOpen(true)}>
            Add Schedule
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      <Paper sx={{ p: 2, mb: 2, bgcolor: 'success.main', color: 'white' }}>
        <Box display="flex" alignItems="center">
          <Schedule sx={{ mr: 1 }} />
          <Box>
            <Typography variant="subtitle2">Schedule Management</Typography>
            <Typography variant="body2">
              Configure time-based schedules for automated call generation
            </Typography>
          </Box>
        </Box>
      </Paper>

      <TableContainer component={Paper}>
        <Table>
          <TableHead>
            <TableRow>
              <TableCell>Schedule Name</TableCell>
              <TableCell>Day Type</TableCell>
              <TableCell>Start Time</TableCell>
              <TableCell>End Time</TableCell>
              <TableCell>Country</TableCell>
              <TableCell>Carrier</TableCell>
            </TableRow>
          </TableHead>
          <TableBody>
            {schedules.length === 0 ? (
              <TableRow>
                <TableCell colSpan={6} align="center">
                  No schedules configured. Add schedules to automate call generation.
                </TableCell>
              </TableRow>
            ) : (
              schedules.map((schedule, index) => (
                <TableRow key={schedule.name || index}>
                  <TableCell>{schedule.name}</TableCell>
                  <TableCell>{schedule.day_type}</TableCell>
                  <TableCell>{schedule.start_time}</TableCell>
                  <TableCell>{schedule.end_time}</TableCell>
                  <TableCell>{schedule.country || 'All'}</TableCell>
                  <TableCell>{schedule.carrier || 'All'}</TableCell>
                </TableRow>
              ))
            )}
          </TableBody>
        </Table>
      </TableContainer>

      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)} maxWidth="sm" fullWidth>
        <DialogTitle>Add Call Schedule</DialogTitle>
        <DialogContent>
          <Grid container spacing={2}>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Schedule Name"
                value={formData.scheduleName}
                onChange={(e) => setFormData({...formData, scheduleName: e.target.value})}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <FormControl fullWidth margin="normal">
                <InputLabel>Day Type</InputLabel>
                <Select
                  value={formData.dayType}
                  onChange={(e) => setFormData({...formData, dayType: e.target.value})}
                >
                  <MenuItem value="weekday">Weekdays</MenuItem>
                  <MenuItem value="weekend">Weekends</MenuItem>
                  <MenuItem value="monday">Monday</MenuItem>
                  <MenuItem value="tuesday">Tuesday</MenuItem>
                  <MenuItem value="wednesday">Wednesday</MenuItem>
                  <MenuItem value="thursday">Thursday</MenuItem>
                  <MenuItem value="friday">Friday</MenuItem>
                  <MenuItem value="saturday">Saturday</MenuItem>
                  <MenuItem value="sunday">Sunday</MenuItem>
                  <MenuItem value="all">All Days</MenuItem>
                </Select>
              </FormControl>
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Start Time"
                type="time"
                value={formData.startTime}
                onChange={(e) => setFormData({...formData, startTime: e.target.value})}
                InputLabelProps={{ shrink: true }}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="End Time"
                type="time"
                value={formData.endTime}
                onChange={(e) => setFormData({...formData, endTime: e.target.value})}
                InputLabelProps={{ shrink: true }}
              />
            </Grid>
            <Grid item xs={12} md={6}>
              <TextField
                fullWidth
                margin="normal"
                label="Country (Optional)"
                value={formData.scheduleCountry}
                onChange={(e) => setFormData({...formData, scheduleCountry: e.target.value})}
                placeholder="US, CL, BR"
              />
            </Grid>
            <Grid item xs={12}>
              <TextField
                fullWidth
                margin="normal"
                label="Carrier (Optional)"
                value={formData.scheduleCarrier}
                onChange={(e) => setFormData({...formData, scheduleCarrier: e.target.value})}
                placeholder="AT&T, Movistar, Verizon"
              />
            </Grid>
          </Grid>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)}>Cancel</Button>
          <Button onClick={handleSave} variant="contained">Add Schedule</Button>
        </DialogActions>
      </Dialog>
    </Box>
  );
}

export default Schedules;
