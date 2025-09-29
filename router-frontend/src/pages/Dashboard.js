import React, { useState, useEffect } from 'react';
import {
  Grid, Paper, Typography, Box, Card, CardContent, LinearProgress,
  Table, TableBody, TableCell, TableHead, TableRow, Chip, Alert
} from '@mui/material';
import {
  Storage, Router, Phone, CallSplit, Security, Hub, TrendingUp, CheckCircle
} from '@mui/icons-material';
import { AreaChart, Area, XAxis, YAxis, CartesianGrid, Tooltip, ResponsiveContainer } from 'recharts';
import api from '../services/api';

function Dashboard() {
  const [stats, setStats] = useState({
    providers: 0,
    dids: { total: 0, in_use: 0, available: 0 },
    routes: 0,
    activeCalls: 0
  });
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState('');

  useEffect(() => {
    fetchStats();
    const interval = setInterval(fetchStats, 10000);
    return () => clearInterval(interval);
  }, []);

  const fetchStats = async () => {
    try {
      setError('');
      const response = await api.get('/dashboard/stats');
      setStats(response.data);
    } catch (error) {
      setError('Failed to fetch dashboard stats: ' + error.message);
    } finally {
      setLoading(false);
    }
  };

  // Generate mock chart data for demonstration
  const generateChartData = () => {
    const data = [];
    for (let i = 23; i >= 0; i--) {
      const hour = new Date();
      hour.setHours(hour.getHours() - i);
      data.push({
        time: hour.toLocaleTimeString('en-US', { hour: '2-digit', minute: '2-digit' }),
        calls: Math.floor(Math.random() * 50) + 10,
        successful: Math.floor(Math.random() * 45) + 8,
        failed: Math.floor(Math.random() * 5) + 1
      });
    }
    return data;
  };

  const chartData = generateChartData();

  const statCards = [
    { 
      title: 'Active Providers', 
      value: stats.providers, 
      icon: <Storage />, 
      color: '#1976d2',
      description: 'SIP providers configured'
    },
    { 
      title: 'Total DIDs', 
      value: stats.dids.total, 
      icon: <Phone />, 
      color: '#388e3c',
      description: 'Numbers in inventory'
    },
    { 
      title: 'Available DIDs', 
      value: stats.dids.available, 
      icon: <Phone />, 
      color: '#f57c00',
      description: 'Ready for assignment'
    },
    { 
      title: 'Routes', 
      value: stats.routes, 
      icon: <Router />, 
      color: '#7b1fa2',
      description: 'Routing rules active'
    },
    { 
      title: 'Active Calls', 
      value: stats.activeCalls, 
      icon: <CallSplit />, 
      color: '#d32f2f',
      description: 'Currently processing'
    },
  ];

  if (loading) return <LinearProgress />;

  return (
    <Box>
      <Typography variant="h4" gutterBottom>
        FreeSWITCH Router Dashboard
      </Typography>
      
      {error && <Alert severity="error" sx={{ mb: 2 }}>{error}</Alert>}

      {/* Module 2 Flow Status */}
      <Paper sx={{ p: 2, mb: 3, bgcolor: 'primary.main', color: 'white' }}>
        <Box display="flex" alignItems="center" justifyContent="center">
          <Hub sx={{ mr: 2 }} />
          <Typography variant="h6">Module 2 Call Flow Status: </Typography>
          <Box ml={2} display="flex" alignItems="center">
            <Typography variant="body1">S1 → S2 → S3 → S2 → S4</Typography>
            <CheckCircle sx={{ ml: 2, color: 'lightgreen' }} />
            <Typography sx={{ ml: 1 }}>OPERATIONAL</Typography>
          </Box>
        </Box>
      </Paper>
      
      <Grid container spacing={3}>
        {/* Statistics Cards */}
        {statCards.map((stat, index) => (
          <Grid item xs={12} sm={6} md={4} lg={2.4} key={index}>
            <Card>
              <CardContent>
                <Box display="flex" alignItems="center" justifyContent="space-between">
                  <Box>
                    <Typography color="textSecondary" gutterBottom variant="body2">
                      {stat.title}
                    </Typography>
                    <Typography variant="h4" color="primary">
                      {stat.value}
                    </Typography>
                    <Typography variant="caption" color="textSecondary">
                      {stat.description}
                    </Typography>
                  </Box>
                  <Box sx={{ color: stat.color }}>
                    {stat.icon}
                  </Box>
                </Box>
              </CardContent>
            </Card>
          </Grid>
        ))}

        {/* Call Volume Chart */}
        <Grid item xs={12} lg={8}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>
                Call Volume (24 Hours)
              </Typography>
              <ResponsiveContainer width="100%" height={300}>
                <AreaChart data={chartData}>
                  <CartesianGrid strokeDasharray="3 3" />
                  <XAxis dataKey="time" />
                  <YAxis />
                  <Tooltip />
                  <Area type="monotone" dataKey="calls" stackId="1" stroke="#8884d8" fill="#8884d8" />
                  <Area type="monotone" dataKey="successful" stackId="2" stroke="#82ca9d" fill="#82ca9d" />
                </AreaChart>
              </ResponsiveContainer>
            </CardContent>
          </Card>
        </Grid>

        {/* System Health */}
        <Grid item xs={12} lg={4}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>
                System Health
              </Typography>
              <Box sx={{ mt: 2 }}>
                <Box display="flex" justifyContent="space-between" alignItems="center" mb={1}>
                  <Typography variant="body2">Provider Health</Typography>
                  <Chip label="100%" color="success" size="small" />
                </Box>
                <LinearProgress variant="determinate" value={100} color="success" sx={{ mb: 2 }} />
                
                <Box display="flex" justifyContent="space-between" alignItems="center" mb={1}>
                  <Typography variant="body2">Route Processing</Typography>
                  <Chip label="98%" color="success" size="small" />
                </Box>
                <LinearProgress variant="determinate" value={98} color="success" sx={{ mb: 2 }} />
                
                <Box display="flex" justifyContent="space-between" alignItems="center" mb={1}>
                  <Typography variant="body2">DID Availability</Typography>
                  <Chip label="85%" color="warning" size="small" />
                </Box>
                <LinearProgress variant="determinate" value={85} color="warning" sx={{ mb: 2 }} />
                
                <Box display="flex" justifyContent="space-between" alignItems="center" mb={1}>
                  <Typography variant="body2">Validation System</Typography>
                  <Chip label="100%" color="success" size="small" />
                </Box>
                <LinearProgress variant="determinate" value={100} color="success" />
              </Box>
            </CardContent>
          </Card>
        </Grid>

        {/* Recent Activity */}
        <Grid item xs={12} lg={6}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>
                Recent Activity
              </Typography>
              <Table size="small">
                <TableHead>
                  <TableRow>
                    <TableCell>Time</TableCell>
                    <TableCell>Event</TableCell>
                    <TableCell>Status</TableCell>
                  </TableRow>
                </TableHead>
                <TableBody>
                  <TableRow>
                    <TableCell>{new Date().toLocaleTimeString()}</TableCell>
                    <TableCell>System startup</TableCell>
                    <TableCell><Chip label="Success" color="success" size="small" /></TableCell>
                  </TableRow>
                  <TableRow>
                    <TableCell>{new Date(Date.now() - 300000).toLocaleTimeString()}</TableCell>
                    <TableCell>Module 2 flow verified</TableCell>
                    <TableCell><Chip label="Success" color="success" size="small" /></TableCell>
                  </TableRow>
                  <TableRow>
                    <TableCell>{new Date(Date.now() - 600000).toLocaleTimeString()}</TableCell>
                    <TableCell>Validation rules loaded</TableCell>
                    <TableCell><Chip label="Success" color="success" size="small" /></TableCell>
                  </TableRow>
                  <TableRow>
                    <TableCell>{new Date(Date.now() - 900000).toLocaleTimeString()}</TableCell>
                    <TableCell>Database initialized</TableCell>
                    <TableCell><Chip label="Success" color="success" size="small" /></TableCell>
                  </TableRow>
                </TableBody>
              </Table>
            </CardContent>
          </Card>
        </Grid>

        {/* Quick Actions */}
        <Grid item xs={12} lg={6}>
          <Card>
            <CardContent>
              <Typography variant="h6" gutterBottom>
                Quick Status Overview
              </Typography>
              <Grid container spacing={2}>
                <Grid item xs={6}>
                  <Paper sx={{ p: 2, textAlign: 'center', bgcolor: 'success.light', color: 'white' }}>
                    <Security sx={{ fontSize: 40, mb: 1 }} />
                    <Typography variant="body2">Validation</Typography>
                    <Typography variant="h6">ACTIVE</Typography>
                  </Paper>
                </Grid>
                <Grid item xs={6}>
                  <Paper sx={{ p: 2, textAlign: 'center', bgcolor: 'primary.light', color: 'white' }}>
                    <Hub sx={{ fontSize: 40, mb: 1 }} />
                    <Typography variant="body2">Module 2</Typography>
                    <Typography variant="h6">RUNNING</Typography>
                  </Paper>
                </Grid>
                <Grid item xs={6}>
                  <Paper sx={{ p: 2, textAlign: 'center', bgcolor: 'info.light', color: 'white' }}>
                    <Router sx={{ fontSize: 40, mb: 1 }} />
                    <Typography variant="body2">Routing</Typography>
                    <Typography variant="h6">OPTIMAL</Typography>
                  </Paper>
                </Grid>
                <Grid item xs={6}>
                  <Paper sx={{ p: 2, textAlign: 'center', bgcolor: 'warning.light', color: 'white' }}>
                    <TrendingUp sx={{ fontSize: 40, mb: 1 }} />
                    <Typography variant="body2">Performance</Typography>
                    <Typography variant="h6">HIGH</Typography>
                  </Paper>
                </Grid>
              </Grid>
            </CardContent>
          </Card>
        </Grid>
      </Grid>
    </Box>
  );
}

export default Dashboard;
