import React from 'react';
import {
  Grid, Card, CardContent, Typography, TextField, Slider, Switch,
  FormControl, InputLabel, Select, MenuItem, FormControlLabel
} from '@mui/material';

function ParameterControl({ parameters, onChange }) {
  const handleChange = (field, value) => {
    onChange({ ...parameters, [field]: value });
  };

  return (
    <Grid container spacing={3}>
      <Grid item xs={12} md={4}>
        <Card>
          <CardContent>
            <Typography variant="h6" gutterBottom>
              Call Duration (ACD)
            </Typography>
            <Grid container spacing={2}>
              <Grid item xs={6}>
                <TextField
                  fullWidth
                  label="Min (seconds)"
                  type="number"
                  value={parameters.acdMin}
                  onChange={(e) => handleChange('acdMin', parseInt(e.target.value))}
                />
              </Grid>
              <Grid item xs={6}>
                <TextField
                  fullWidth
                  label="Max (seconds)"
                  type="number"
                  value={parameters.acdMax}
                  onChange={(e) => handleChange('acdMax', parseInt(e.target.value))}
                />
              </Grid>
            </Grid>
            <FormControl fullWidth sx={{ mt: 2 }}>
              <InputLabel>Distribution</InputLabel>
              <Select
                value={parameters.acdDistribution || 'normal'}
                onChange={(e) => handleChange('acdDistribution', e.target.value)}
              >
                <MenuItem value="normal">Normal</MenuItem>
                <MenuItem value="uniform">Uniform</MenuItem>
                <MenuItem value="exponential">Exponential</MenuItem>
              </Select>
            </FormControl>
          </CardContent>
        </Card>
      </Grid>

      <Grid item xs={12} md={4}>
        <Card>
          <CardContent>
            <Typography variant="h6" gutterBottom>
              Answer Rate (ASR)
            </Typography>
            <Typography>Target: {parameters.asr}%</Typography>
            <Slider
              value={parameters.asr}
              onChange={(e, v) => handleChange('asr', v)}
              min={0}
              max={100}
              marks={[
                { value: 0, label: '0%' },
                { value: 50, label: '50%' },
                { value: 100, label: '100%' }
              ]}
            />
            <TextField
              fullWidth
              label="Variation (+/- %)"
              type="number"
              value={parameters.asrVariation || 5}
              onChange={(e) => handleChange('asrVariation', parseInt(e.target.value))}
              sx={{ mt: 2 }}
            />
          </CardContent>
        </Card>
      </Grid>

      <Grid item xs={12} md={4}>
        <Card>
          <CardContent>
            <Typography variant="h6" gutterBottom>
              Concurrent Calls
            </Typography>
            <TextField
              fullWidth
              label="Minimum"
              type="number"
              value={parameters.minCalls}
              onChange={(e) => handleChange('minCalls', parseInt(e.target.value))}
              sx={{ mb: 2 }}
            />
            <TextField
              fullWidth
              label="Maximum"
              type="number"
              value={parameters.maxCalls}
              onChange={(e) => handleChange('maxCalls', parseInt(e.target.value))}
            />
          </CardContent>
        </Card>
      </Grid>

      <Grid item xs={12} md={6}>
        <Card>
          <CardContent>
            <Typography variant="h6" gutterBottom>
              Rate Control
            </Typography>
            <Grid container spacing={2}>
              <Grid item xs={6}>
                <TextField
                  fullWidth
                  label="Increase Rate (calls/min)"
                  type="number"
                  value={parameters.increaseRate}
                  onChange={(e) => handleChange('increaseRate', parseInt(e.target.value))}
                />
              </Grid>
              <Grid item xs={6}>
                <TextField
                  fullWidth
                  label="Decrease Rate (calls/min)"
                  type="number"
                  value={parameters.decreaseRate}
                  onChange={(e) => handleChange('decreaseRate', parseInt(e.target.value))}
                />
              </Grid>
            </Grid>
          </CardContent>
        </Card>
      </Grid>

      <Grid item xs={12} md={6}>
        <Card>
          <CardContent>
            <Typography variant="h6" gutterBottom>
              Traffic Pattern
            </Typography>
            <FormControl fullWidth>
              <InputLabel>Pattern Type</InputLabel>
              <Select
                value={parameters.trafficPattern || 'organic'}
                onChange={(e) => handleChange('trafficPattern', e.target.value)}
              >
                <MenuItem value="organic">Organic</MenuItem>
                <MenuItem value="constant">Constant</MenuItem>
                <MenuItem value="burst">Burst</MenuItem>
              </Select>
            </FormControl>
            <FormControlLabel
              control={
                <Switch
                  checked={parameters.autopilotEnabled}
                  onChange={(e) => handleChange('autopilotEnabled', e.target.checked)}
                />
              }
              label="Enable Autopilot"
              sx={{ mt: 2 }}
            />
          </CardContent>
        </Card>
      </Grid>
    </Grid>
  );
}

export default ParameterControl;
