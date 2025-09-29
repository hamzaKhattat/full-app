import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Grid, Card, CardContent,
  TextField, FormControl, InputLabel, Select, MenuItem,
  Slider, Switch, FormControlLabel, Tabs, Tab,
  Alert, CircularProgress, Chip
} from '@mui/material';
import { PlayArrow, Stop, Save, Refresh } from '@mui/icons-material';
import api from '../services/api';

function CallGenerator() {
  const [activeTab, setActiveTab] = useState(0);
  const [loading, setLoading] = useState(false);
  const [status, setStatus] = useState('idle');
  const [providers, setProviders] = useState([]);
  const [output, setOutput] = useState('');
  const [error, setError] = useState('');
  
  const [parameters, setParameters] = useState({
    profile: 'default',
    providerB: '',
    acdMin: 180,
    acdMax: 480,
    asr: 50,
    minCalls: 0,
    maxCalls: 500,
    increaseRate: 10,
    decreaseRate: 5,
    autopilot: 'off'
  });

  const [providerForm, setProviderForm] = useState({
    providerName: '',
    host: '',
    port: 5060,
    authType: 'ip',
    authUsername: '',
    authPassword: '',
    codecs: 'PCMU,PCMA,G729'
  });

  useEffect(() => {
    fetchProviders();
    fetchStatus();
  }, []);

  const fetchProviders = async () => {
    const cmd = 'callgen provider list';
    const result = await executeCommand(cmd);
    // Parse provider list from output
    if (result && result.includes('Provider')) {
      const lines = result.split('\n');
      const provs = lines.filter(l => l.includes('Provider')).map(l => {
        const match = l.match(/Provider:\s*(\S+)/);
        return match ? match[1] : null;
      }).filter(Boolean);
      setProviders(provs);
    }
  };

  const fetchStatus = async () => {
    const result = await executeCommand('callgen status');
    if (result) {
      setOutput(result);
      if (result.includes('running')) {
        setStatus('running');
      } else if (result.includes('stopped')) {
        setStatus('stopped');
      } else {
        setStatus('idle');
      }
    }
  };

  const executeCommand = async (cmd) => {
    try {
      const response = await api.post('/api/execute', { command: cmd });
      return response.data.output;
    } catch (error) {
      console.error('Command failed:', error);
      setError(error.message);
      return null;
    }
  };

  const handleAddProvider = async () => {
    setLoading(true);
    setError('');
    
    let cmd = `callgen provider add --provider-name "${providerForm.providerName}" --host ${providerForm.host} --port ${providerForm.port}`;
    
    if (providerForm.authType === 'userpass') {
      cmd += ` --auth-type userpass --auth-username ${providerForm.authUsername} --auth-password ${providerForm.authPassword}`;
    } else {
      cmd += ` --auth-type ip`;
    }
    
    cmd += ` --codecs ${providerForm.codecs}`;
    
    const result = await executeCommand(cmd);
    setOutput(result || '');
    
    if (result && !result.includes('error')) {
      await fetchProviders();
      setProviderForm({
        providerName: '',
        host: '',
        port: 5060,
        authType: 'ip',
        authUsername: '',
        authPassword: '',
        codecs: 'PCMU,PCMA,G729'
      });
    }
    
    setLoading(false);
  };

  const handleStart = async () => {
    if (!parameters.providerB) {
      setError('Please select a destination provider');
      return;
    }
    
    setLoading(true);
    setError('');
    
    const cmd = `callgen start --profile ${parameters.profile} --provider-b "${parameters.providerB}" --acd-min ${parameters.acdMin} --acd-max ${parameters.acdMax} --asr ${parameters.asr} --min-calls ${parameters.minCalls} --max-calls ${parameters.maxCalls} --increase-rate ${parameters.increaseRate} --decrease-rate ${parameters.decreaseRate} --autopilot ${parameters.autopilot}`;
    
    const result = await executeCommand(cmd);
    setOutput(result || '');
    
    if (result && !result.includes('error')) {
      setStatus('running');
    }
    
    setLoading(false);
  };

  const handleStop = async () => {
    setLoading(true);
    const result = await executeCommand('callgen stop');
    setOutput(result || '');
    setStatus('stopped');
    setLoading(false);
  };

  const handleTestCall = async () => {
    const cmd = `callgen test --ani 15551234567 --dnis 18005551234 --provider "${parameters.providerB}" --duration 30`;
    const result = await executeCommand(cmd);
    setOutput(result || '');
  };

  return (
    <Box>
      <Box display="flex" justifyContent="space-between" alignItems="center" mb={3}>
        <Typography variant="h4">Call Generator Control</Typography>
        <Box>
          <Chip 
            label={`Status: ${status.toUpperCase()}`} 
            color={status === 'running' ? 'success' : 'default'}
            sx={{ mr: 2 }}
          />
          <Button
            startIcon={<PlayArrow />}
            onClick={handleStart}
            disabled={loading || status === 'running'}
            variant="contained"
            color="success"
            sx={{ mr: 1 }}
          >
            Start
          </Button>
          <Button
            startIcon={<Stop />}
            onClick={handleStop}
            disabled={loading || status !== 'running'}
            variant="contained"
            color="error"
            sx={{ mr: 1 }}
          >
            Stop
          </Button>
          <Button
            startIcon={<Refresh />}
            onClick={fetchStatus}
            disabled={loading}
          >
            Refresh
          </Button>
        </Box>
      </Box>

      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      <Tabs value={activeTab} onChange={(e, v) => setActiveTab(v)}>
        <Tab label="Parameters" />
        <Tab label="Providers" />
        <Tab label="Output" />
      </Tabs>

      {activeTab === 0 && (
        <Grid container spacing={3} sx={{ mt: 1 }}>
          <Grid item xs={12}>
            <Card>
              <CardContent>
                <Typography variant="h6" gutterBottom>Generation Parameters</Typography>
                <Grid container spacing={2}>
                  <Grid item xs={12} md={4}>
                    <TextField
                      fullWidth
                      label="Profile Name"
                      value={parameters.profile}
                      onChange={(e) => setParameters({...parameters, profile: e.target.value})}
                    />
                  </Grid>
                  <Grid item xs={12} md={4}>
                    <FormControl fullWidth>
                      <InputLabel>Destination Provider</InputLabel>
                      <Select
                        value={parameters.providerB}
                        onChange={(e) => setParameters({...parameters, providerB: e.target.value})}
                      >
                        <MenuItem value="">Select Provider</MenuItem>
                        {providers.map(p => (
                          <MenuItem key={p} value={p}>{p}</MenuItem>
                        ))}
                      </Select>
                    </FormControl>
                  </Grid>
                  <Grid item xs={12} md={4}>
                    <FormControl fullWidth>
                      <InputLabel>Autopilot</InputLabel>
                      <Select
                        value={parameters.autopilot}
                        onChange={(e) => setParameters({...parameters, autopilot: e.target.value})}
                      >
                        <MenuItem value="off">Off</MenuItem>
                        <MenuItem value="on">On</MenuItem>
                      </Select>
                    </FormControl>
                  </Grid>
                </Grid>
              </CardContent>
            </Card>
          </Grid>

          <Grid item xs={12} md={6}>
            <Card>
              <CardContent>
                <Typography variant="h6" gutterBottom>Call Duration (ACD)</Typography>
                <Grid container spacing={2}>
                  <Grid item xs={6}>
                    <TextField
                      fullWidth
                      label="Min (seconds)"
                      type="number"
                      value={parameters.acdMin}
                      onChange={(e) => setParameters({...parameters, acdMin: parseInt(e.target.value)})}
                    />
                  </Grid>
                  <Grid item xs={6}>
                    <TextField
                      fullWidth
                      label="Max (seconds)"
                      type="number"
                      value={parameters.acdMax}
                      onChange={(e) => setParameters({...parameters, acdMax: parseInt(e.target.value)})}
                    />
                  </Grid>
                </Grid>
              </CardContent>
            </Card>
          </Grid>

          <Grid item xs={12} md={6}>
            <Card>
              <CardContent>
                <Typography variant="h6" gutterBottom>Answer Seizure Ratio</Typography>
                <Typography>ASR: {parameters.asr}%</Typography>
                <Slider
                  value={parameters.asr}
                  onChange={(e, v) => setParameters({...parameters, asr: v})}
                  min={0}
                  max={100}
                  marks={[
                    { value: 0, label: '0%' },
                    { value: 50, label: '50%' },
                    { value: 100, label: '100%' }
                  ]}
                />
              </CardContent>
            </Card>
          </Grid>

          <Grid item xs={12} md={6}>
            <Card>
              <CardContent>
                <Typography variant="h6" gutterBottom>Concurrent Calls</Typography>
                <Grid container spacing={2}>
                  <Grid item xs={6}>
                    <TextField
                      fullWidth
                      label="Minimum"
                      type="number"
                      value={parameters.minCalls}
                      onChange={(e) => setParameters({...parameters, minCalls: parseInt(e.target.value)})}
                    />
                  </Grid>
                  <Grid item xs={6}>
                    <TextField
                      fullWidth
                      label="Maximum"
                      type="number"
                      value={parameters.maxCalls}
                      onChange={(e) => setParameters({...parameters, maxCalls: parseInt(e.target.value)})}
                    />
                  </Grid>
                </Grid>
              </CardContent>
            </Card>
          </Grid>

          <Grid item xs={12} md={6}>
            <Card>
              <CardContent>
                <Typography variant="h6" gutterBottom>Rate Control</Typography>
                <Grid container spacing={2}>
                  <Grid item xs={6}>
                    <TextField
                      fullWidth
                      label="Increase Rate (calls/min)"
                      type="number"
                      value={parameters.increaseRate}
                      onChange={(e) => setParameters({...parameters, increaseRate: parseInt(e.target.value)})}
                    />
                  </Grid>
                  <Grid item xs={6}>
                    <TextField
                      fullWidth
                      label="Decrease Rate (calls/min)"
                      type="number"
                      value={parameters.decreaseRate}
                      onChange={(e) => setParameters({...parameters, decreaseRate: parseInt(e.target.value)})}
                    />
                  </Grid>
                </Grid>
              </CardContent>
            </Card>
          </Grid>

          <Grid item xs={12}>
            <Button
              variant="outlined"
              onClick={handleTestCall}
              disabled={!parameters.providerB}
            >
              Make Test Call
            </Button>
          </Grid>
        </Grid>
      )}

      {activeTab === 1 && (
        <Box sx={{ mt: 2 }}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>Add Provider</Typography>
              <Grid container spacing={2}>
                <Grid item xs={12} md={4}>
                  <TextField
                    fullWidth
                    label="Provider Name"
                    value={providerForm.providerName}
                    onChange={(e) => setProviderForm({...providerForm, providerName: e.target.value})}
                  />
                </Grid>
                <Grid item xs={12} md={4}>
                  <TextField
                    fullWidth
                    label="Host IP/Domain"
                    value={providerForm.host}
                    onChange={(e) => setProviderForm({...providerForm, host: e.target.value})}
                  />
                </Grid>
                <Grid item xs={12} md={4}>
                  <TextField
                    fullWidth
                    label="Port"
                    type="number"
                    value={providerForm.port}
                    onChange={(e) => setProviderForm({...providerForm, port: parseInt(e.target.value)})}
                  />
                </Grid>
                <Grid item xs={12} md={4}>
                  <FormControl fullWidth>
                    <InputLabel>Auth Type</InputLabel>
                    <Select
                      value={providerForm.authType}
                      onChange={(e) => setProviderForm({...providerForm, authType: e.target.value})}
                    >
                      <MenuItem value="ip">IP Authentication</MenuItem>
                      <MenuItem value="userpass">Username/Password</MenuItem>
                    </Select>
                  </FormControl>
                </Grid>
                {providerForm.authType === 'userpass' && (
                  <>
                    <Grid item xs={12} md={4}>
                      <TextField
                        fullWidth
                        label="Username"
                        value={providerForm.authUsername}
                        onChange={(e) => setProviderForm({...providerForm, authUsername: e.target.value})}
                      />
                    </Grid>
                    <Grid item xs={12} md={4}>
                      <TextField
                        fullWidth
                        label="Password"
                        type="password"
                        value={providerForm.authPassword}
                        onChange={(e) => setProviderForm({...providerForm, authPassword: e.target.value})}
                      />
                    </Grid>
                  </>
                )}
                <Grid item xs={12} md={8}>
                  <TextField
                    fullWidth
                    label="Codecs"
                    value={providerForm.codecs}
                    onChange={(e) => setProviderForm({...providerForm, codecs: e.target.value})}
                  />
                </Grid>
                <Grid item xs={12}>
                  <Button
                    variant="contained"
                    onClick={handleAddProvider}
                    disabled={loading || !providerForm.providerName || !providerForm.host}
                  >
                    Add Provider
                  </Button>
                </Grid>
              </Grid>
            </CardContent>
          </Card>
        </Box>
      )}

      {activeTab === 2 && (
        <Box sx={{ mt: 2 }}>
          <Paper sx={{ p: 2, bgcolor: 'grey.900', color: 'white', minHeight: 400 }}>
            <Typography variant="subtitle2" gutterBottom>Command Output:</Typography>
            <pre style={{ whiteSpace: 'pre-wrap', fontSize: '0.9rem' }}>
              {output || 'No output yet. Execute a command to see results.'}
            </pre>
          </Paper>
        </Box>
      )}
    </Box>
  );
}

export default CallGenerator;
