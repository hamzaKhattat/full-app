import React, { useState } from 'react';
import {
  Box, Paper, Typography, Button, Grid, Card, CardContent, 
  TextField, FormControl, InputLabel, Select, MenuItem, Alert
} from '@mui/material';
import { BarChart, GetApp } from '@mui/icons-material';
import api from '../services/api';

function Reports() {
  const [reportData, setReportData] = useState('');
  const [loading, setLoading] = useState(false);
  const [filters, setFilters] = useState({
    startDate: new Date().toISOString().slice(0, 10),
    endDate: new Date().toISOString().slice(0, 10),
    provider: '',
    country: '',
    carrier: ''
  });
  const [error, setError] = useState('');

  const generateReport = async () => {
    setLoading(true);
    try {
      setError('');
      const response = await api.get('/callgen/reports', { params: filters });
      setReportData(response.data.output);
    } catch (error) {
      setError('Failed to generate report: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const downloadReport = () => {
    const element = document.createElement('a');
    const file = new Blob([reportData], { type: 'text/plain' });
    element.href = URL.createObjectURL(file);
    element.download = `callgen-report-${filters.startDate}-to-${filters.endDate}.txt`;
    document.body.appendChild(element);
    element.click();
    document.body.removeChild(element);
  };

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Call Generation Reports</Typography>
        <Button
          startIcon={<GetApp />}
          onClick={downloadReport}
          disabled={!reportData}
        >
          Download Report
        </Button>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      <Paper sx={{ p: 2, mb: 2, bgcolor: 'warning.main', color: 'white' }}>
        <Box display="flex" alignItems="center">
          <BarChart sx={{ mr: 1 }} />
          <Box>
            <Typography variant="subtitle2">CDR Reports & Analytics</Typography>
            <Typography variant="body2">
              Generate detailed reports on call generation activity and statistics
            </Typography>
          </Box>
        </Box>
      </Paper>

      <Grid container spacing={3}>
        <Grid item xs={12} md={4}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>Report Filters</Typography>
              <Grid container spacing={2}>
                <Grid item xs={12}>
                  <TextField
                    fullWidth
                    label="Start Date"
                    type="date"
                    value={filters.startDate}
                    onChange={(e) => setFilters({...filters, startDate: e.target.value})}
                    InputLabelProps={{ shrink: true }}
                  />
                </Grid>
                <Grid item xs={12}>
                  <TextField
                    fullWidth
                    label="End Date"
                    type="date"
                    value={filters.endDate}
                    onChange={(e) => setFilters({...filters, endDate: e.target.value})}
                    InputLabelProps={{ shrink: true }}
                  />
                </Grid>
                <Grid item xs={12}>
                  <TextField
                    fullWidth
                    label="Provider Filter"
                    value={filters.provider}
                    onChange={(e) => setFilters({...filters, provider: e.target.value})}
                    placeholder="Provider name"
                  />
                </Grid>
                <Grid item xs={12}>
                  <TextField
                    fullWidth
                    label="Country Filter"
                    value={filters.country}
                    onChange={(e) => setFilters({...filters, country: e.target.value})}
                    placeholder="US, CL, BR"
                  />
                </Grid>
                <Grid item xs={12}>
                  <TextField
                    fullWidth
                    label="Carrier Filter"
                    value={filters.carrier}
                    onChange={(e) => setFilters({...filters, carrier: e.target.value})}
                    placeholder="AT&T, Movistar"
                  />
                </Grid>
                <Grid item xs={12}>
                  <Button
                    fullWidth
                    variant="contained"
                    onClick={generateReport}
                    disabled={loading}
                  >
                    {loading ? 'Generating...' : 'Generate Report'}
                  </Button>
                </Grid>
              </Grid>
            </CardContent>
          </Card>
        </Grid>
        
        <Grid item xs={12} md={8}>
          <Paper sx={{ p: 2, height: '600px', overflow: 'auto' }}>
            <Typography variant="h6" gutterBottom>Report Output</Typography>
            <Paper 
              sx={{ 
                p: 2, 
                bgcolor: 'grey.900', 
                color: 'white',
                height: 'calc(100% - 40px)',
                overflow: 'auto',
                fontFamily: 'monospace'
              }}
            >
              <pre style={{ margin: 0, whiteSpace: 'pre-wrap', fontSize: '0.875rem' }}>
                {reportData || 'Click "Generate Report" to create a call generation report with the selected filters.'}
              </pre>
            </Paper>
          </Paper>
        </Grid>
      </Grid>
    </Box>
  );
}

export default Reports;
