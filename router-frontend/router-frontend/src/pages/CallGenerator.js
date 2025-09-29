import React, { useState, useEffect } from 'react';
import {
  Box, Paper, Typography, Button, Grid, Card, CardContent,
  TextField, FormControl, InputLabel, Select, MenuItem,
  Slider, Switch, FormControlLabel, Tabs, Tab,
  Dialog, DialogTitle, DialogContent, DialogActions,
  Table, TableBody, TableCell, TableHead, TableRow,
  CircularProgress, Alert, Chip, LinearProgress,
  Accordion, AccordionSummary, AccordionDetails
} from '@mui/material';
import {
  PlayArrow, Stop, Schedule, TrendingUp, Settings,
  CloudUpload, ExpandMore, AutoMode, Assessment
} from '@mui/icons-material';
import { LineChart, Line, AreaChart, Area, XAxis, YAxis, CartesianGrid, Tooltip, ResponsiveContainer } from 'recharts';
import api from '../services/api';

function CallGenerator() {
  const [activeTab, setActiveTab] = useState(0);
  const [loading, setLoading] = useState(false);
  const [generatorStatus, setGeneratorStatus] = useState('idle');
  const [error, setError] = useState('');
  
  const [parameters, setParameters] = useState({
    acdMin: 180,
    acdMax: 480,
    asr: 50,
    minCalls: 0,
    maxCalls: 500,
    increaseRate: 10,
    decreaseRate: 5,
    weekdayStart: '08:00',
    weekdayEnd: '18:00',
    weekendStart: '09:00',
    weekendEnd: '14:00',
    autopilotEnabled: false
  });

  const handleStartGenerator = async () => {
    setLoading(true);
    try {
      const command = buildCommand();
      await api.post('/callgen/execute', { command });
      setGeneratorStatus('running');
    } catch (error) {
      setError('Failed to start: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  const buildCommand = () => {
    return `./router callgen start --acd-min ${parameters.acdMin} --acd-max ${parameters.acdMax} --asr ${parameters.asr} --max-calls ${parameters.maxCalls}`;
  };

  return (
    <Box>
      <Typography variant="h4" gutterBottom>Call Generator Control</Typography>
      
      <Tabs value={activeTab} onChange={(e, v) => setActiveTab(v)}>
        <Tab label="Parameters" />
        <Tab label="Schedule" />
        <Tab label="Autopilot" />
      </Tabs>

      {activeTab === 0 && (
        <Grid container spacing={3} sx={{ mt: 1 }}>
          <Grid item xs={12} md={6}>
            <Card>
              <CardContent>
                <Typography variant="h6">ACD Configuration</Typography>
                <TextField
                  fullWidth
                  label="Min Duration (s)"
                  type="number"
                  value={parameters.acdMin}
                  onChange={(e) => setParameters({...parameters, acdMin: parseInt(e.target.value)})}
                  margin="normal"
                />
                <TextField
                  fullWidth
                  label="Max Duration (s)"
                  type="number"
                  value={parameters.acdMax}
                  onChange={(e) => setParameters({...parameters, acdMax: parseInt(e.target.value)})}
                  margin="normal"
                />
              </CardContent>
            </Card>
          </Grid>
          
          <Grid item xs={12} md={6}>
            <Card>
              <CardContent>
                <Typography variant="h6">ASR Configuration</Typography>
                <Typography>Target ASR: {parameters.asr}%</Typography>
                <Slider
                  value={parameters.asr}
                  onChange={(e, v) => setParameters({...parameters, asr: v})}
                  min={0}
                  max={100}
                />
              </CardContent>
            </Card>
          </Grid>
        </Grid>
      )}

      {error && <Alert severity="error" sx={{ mt: 2 }}>{error}</Alert>}
      
      <Box sx={{ mt: 3 }}>
        <Button
          variant="contained"
          startIcon={<PlayArrow />}
          onClick={handleStartGenerator}
          disabled={loading || generatorStatus === 'running'}
        >
          Start Generator
        </Button>
      </Box>
    </Box>
  );
}

export default CallGenerator;
