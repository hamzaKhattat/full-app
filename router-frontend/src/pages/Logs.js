import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Grid, 
  FormControl, InputLabel, Select, MenuItem, TextField, Chip,
  Tabs, Tab, Alert, CircularProgress
} from '@mui/material';
import { 
  Refresh, Search, Download, PlayArrow, Stop, 
  NetworkCheck, Description, Router, Phone
} from '@mui/icons-material';
import api from '../services/api';

function TabPanel({ children, value, index, ...other }) {
  return (
    <div
      role="tabpanel"
      hidden={value !== index}
      id={`log-tabpanel-${index}`}
      aria-labelledby={`log-tab-${index}`}
      {...other}
    >
      {value === index && (
        <Box sx={{ p: 3 }}>
          {children}
        </Box>
      )}
    </div>
  );
}

function Logs() {
  const [logSources, setLogSources] = useState([]);
  const [selectedSource, setSelectedSource] = useState('freeswitch');
  const [logContent, setLogContent] = useState('');
  const [searchQuery, setSearchQuery] = useState('');
  const [searchResults, setSearchResults] = useState('');
  const [loading, setLoading] = useState(false);
  const [tcpdumpRunning, setTcpdumpRunning] = useState(false);
  const [autoRefresh, setAutoRefresh] = useState(false);
  const [tabValue, setTabValue] = useState(0);
  const [error, setError] = useState('');
  const [lineCount, setLineCount] = useState(100);

  useEffect(() => {
    fetchLogSources();
  }, []);

  useEffect(() => {
    if (autoRefresh && tabValue === 0) {
      const interval = setInterval(() => {
        fetchLogs();
      }, 5000);
      return () => clearInterval(interval);
    }
  }, [autoRefresh, selectedSource, tabValue]);

  const fetchLogSources = async () => {
    try {
      const response = await api.get('/logs/sources');
      setLogSources(response.data);
    } catch (error) {
      setError('Failed to fetch log sources: ' + error.message);
    }
  };

  const fetchLogs = async () => {
    setLoading(true);
    try {
      setError('');
      const response = await api.get(`/logs/read/${selectedSource}?lines=${lineCount}`);
      setLogContent(response.data.content);
    } catch (error) {
      setError('Failed to fetch logs: ' + error.message);
      setLogContent('Error loading logs');
    } finally {
      setLoading(false);
    }
  };

  const handleSearch = async () => {
    if (!searchQuery.trim()) return;
    
    setLoading(true);
    try {
      setError('');
      const response = await api.get(`/logs/search/${selectedSource}?query=${encodeURIComponent(searchQuery)}&lines=${lineCount}`);
      setSearchResults(response.data.content);
      setTabValue(1); // Switch to search tab
    } catch (error) {
      setError('Search failed: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const startTcpdump = async () => {
    setTcpdumpRunning(true);
    setLoading(true);
    try {
      setError('');
      const response = await api.get('/logs/tcpdump/start');
      setLogContent(response.data.content);
      setSelectedSource('tcpdump');
    } catch (error) {
      setError('Failed to start network capture: ' + error.message);
    } finally {
      setTcpdumpRunning(false);
      setLoading(false);
    }
  };

  const downloadLogs = () => {
    const element = document.createElement('a');
    const file = new Blob([logContent], { type: 'text/plain' });
    element.href = URL.createObjectURL(file);
    element.download = `${selectedSource}-logs-${new Date().toISOString().slice(0, 19)}.txt`;
    document.body.appendChild(element);
    element.click();
    document.body.removeChild(element);
  };

  const getSourceIcon = (sourceId) => {
    switch (sourceId) {
      case 'tcpdump': return <NetworkCheck color="primary" />;
      case 'freeswitch': return <Phone color="success" />;
      case 'router': return <Router color="info" />;
      case 'callgen': return <PlayArrow color="warning" />;
      default: return <Description />;
    }
  };

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">System Logs</Typography>
        <Box>
          <Button
            startIcon={<NetworkCheck />}
            onClick={startTcpdump}
            disabled={tcpdumpRunning || loading}
            sx={{ mr: 1 }}
            variant={tcpdumpRunning ? "outlined" : "text"}
          >
            {tcpdumpRunning ? 'Capturing...' : 'Network Capture'}
          </Button>
          <Button
            startIcon={<Refresh />}
            onClick={fetchLogs}
            disabled={loading}
            sx={{ mr: 1 }}
          >
            Refresh
          </Button>
          <Button
            startIcon={<Download />}
            onClick={downloadLogs}
            disabled={!logContent}
          >
            Download
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      {/* Control Panel */}
      <Grid container spacing={3} mb={3}>
        <Grid item xs={12} md={3}>
          <FormControl fullWidth>
            <InputLabel>Log Source</InputLabel>
            <Select
              value={selectedSource}
              onChange={(e) => setSelectedSource(e.target.value)}
            >
              {logSources.map((source) => (
                <MenuItem key={source.id} value={source.id}>
                  <Box display="flex" alignItems="center">
                    {getSourceIcon(source.id)}
                    <Box ml={1}>{source.name}</Box>
                  </Box>
                </MenuItem>
              ))}
            </Select>
          </FormControl>
        </Grid>
        
        <Grid item xs={12} md={2}>
          <TextField
            fullWidth
            label="Lines to Show"
            type="number"
            value={lineCount}
            onChange={(e) => setLineCount(parseInt(e.target.value) || 100)}
            inputProps={{ min: 10, max: 10000 }}
          />
        </Grid>
        
        <Grid item xs={12} md={4}>
          <TextField
            fullWidth
            label="Search in Logs"
            value={searchQuery}
            onChange={(e) => setSearchQuery(e.target.value)}
            onKeyPress={(e) => e.key === 'Enter' && handleSearch()}
          />
        </Grid>
        
        <Grid item xs={12} md={3}>
          <Box display="flex" gap={1} alignItems="center" height="100%">
            <Button
              startIcon={<Search />}
              onClick={handleSearch}
              variant="contained"
              disabled={!searchQuery.trim() || loading}
            >
              Search
            </Button>
            <Button
              startIcon={autoRefresh ? <Stop /> : <PlayArrow />}
              onClick={() => setAutoRefresh(!autoRefresh)}
              variant={autoRefresh ? "outlined" : "text"}
              color={autoRefresh ? "error" : "primary"}
            >
              Auto
            </Button>
          </Box>
        </Grid>
      </Grid>

      {/* Log Source Info */}
      <Paper sx={{ p: 2, mb: 2, bgcolor: 'info.main', color: 'white' }}>
        <Box display="flex" alignItems="center">
          {getSourceIcon(selectedSource)}
          <Box ml={1}>
            <Typography variant="subtitle1">
              {logSources.find(s => s.id === selectedSource)?.name || 'Unknown Source'}
            </Typography>
            <Typography variant="body2">
              {logSources.find(s => s.id === selectedSource)?.description || ''}
            </Typography>
          </Box>
          {autoRefresh && (
            <Chip 
              label="Auto-Refresh ON" 
              color="secondary" 
              size="small" 
              sx={{ ml: 'auto' }}
            />
          )}
        </Box>
      </Paper>

      {/* Tabs for Log Content */}
      <Paper>
        <Tabs value={tabValue} onChange={(e, newValue) => setTabValue(newValue)}>
          <Tab label="Log Content" />
          <Tab label={`Search Results${searchResults ? ` (${searchResults.split('\n').length} lines)` : ''}`} />
        </Tabs>

        <TabPanel value={tabValue} index={0}>
          {loading && <CircularProgress sx={{ mb: 2 }} />}
          <Paper 
            sx={{ 
              p: 2, 
              bgcolor: 'grey.900', 
              color: 'white',
              height: '600px',
              overflow: 'auto',
              fontFamily: 'monospace',
              fontSize: '0.875rem'
            }}
          >
            <pre style={{ margin: 0, whiteSpace: 'pre-wrap' }}>
              {logContent || 'No log content loaded. Click Refresh to load logs.'}
            </pre>
          </Paper>
        </TabPanel>

        <TabPanel value={tabValue} index={1}>
          {loading && <CircularProgress sx={{ mb: 2 }} />}
          <Paper 
            sx={{ 
              p: 2, 
              bgcolor: 'grey.900', 
              color: 'lime',
              height: '600px',
              overflow: 'auto',
              fontFamily: 'monospace',
              fontSize: '0.875rem'
            }}
          >
            <pre style={{ margin: 0, whiteSpace: 'pre-wrap' }}>
              {searchResults || `No search results. Enter a search query and click Search.${searchQuery ? ` Current query: "${searchQuery}"` : ''}`}
            </pre>
          </Paper>
        </TabPanel>
      </Paper>

      {/* Quick Actions */}
      <Grid container spacing={2} sx={{ mt: 2 }}>
        <Grid item xs={12} md={3}>
          <Button
            fullWidth
            variant="outlined"
            onClick={() => {
              setSelectedSource('freeswitch');
              fetchLogs();
            }}
          >
            View FreeSWITCH Logs
          </Button>
        </Grid>
        <Grid item xs={12} md={3}>
          <Button
            fullWidth
            variant="outlined"
            onClick={() => {
              setSelectedSource('router');
              fetchLogs();
            }}
          >
            View Router Logs
          </Button>
        </Grid>
        <Grid item xs={12} md={3}>
          <Button
            fullWidth
            variant="outlined"
            onClick={() => {
              setSelectedSource('callgen');
              fetchLogs();
            }}
          >
            View CallGen Logs
          </Button>
        </Grid>
        <Grid item xs={12} md={3}>
          <Button
            fullWidth
            variant="outlined"
            onClick={startTcpdump}
            disabled={tcpdumpRunning}
          >
            Network Capture
          </Button>
        </Grid>
      </Grid>
    </Box>
  );
}

export default Logs;
