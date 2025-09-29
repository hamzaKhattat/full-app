import React from 'react';
import {
  Grid, Card, CardContent, Typography, TextField, Switch,
  FormControlLabel, Paper
} from '@mui/material';

function ScheduleControl({ schedule, onChange }) {
  const handleChange = (field, value) => {
    onChange({ ...schedule, [field]: value });
  };

  return (
    <Card>
      <CardContent>
        <FormControlLabel
          control={
            <Switch
              checked={schedule.enabled}
              onChange={(e) => handleChange('enabled', e.target.checked)}
            />
          }
          label="Enable Schedule"
        />
        
        <Grid container spacing={3} sx={{ mt: 1 }}>
          <Grid item xs={12} md={6}>
            <Paper sx={{ p: 2 }}>
              <Typography variant="subtitle1">Weekday (Mon-Fri)</Typography>
              <Grid container spacing={2}>
                <Grid item xs={6}>
                  <TextField
                    fullWidth
                    label="Start"
                    type="time"
                    value={schedule.weekdayStart}
                    onChange={(e) => handleChange('weekdayStart', e.target.value)}
                    disabled={!schedule.enabled}
                    InputLabelProps={{ shrink: true }}
                  />
                </Grid>
                <Grid item xs={6}>
                  <TextField
                    fullWidth
                    label="End"
                    type="time"
                    value={schedule.weekdayEnd}
                    onChange={(e) => handleChange('weekdayEnd', e.target.value)}
                    disabled={!schedule.enabled}
                    InputLabelProps={{ shrink: true }}
                  />
                </Grid>
              </Grid>
            </Paper>
          </Grid>
          
          <Grid item xs={12} md={6}>
            <Paper sx={{ p: 2 }}>
              <Typography variant="subtitle1">Weekend (Sat-Sun)</Typography>
              <Grid container spacing={2}>
                <Grid item xs={6}>
                  <TextField
                    fullWidth
                    label="Start"
                    type="time"
                    value={schedule.weekendStart}
                    onChange={(e) => handleChange('weekendStart', e.target.value)}
                    disabled={!schedule.enabled}
                    InputLabelProps={{ shrink: true }}
                  />
                </Grid>
                <Grid item xs={6}>
                  <TextField
                    fullWidth
                    label="End"
                    type="time"
                    value={schedule.weekendEnd}
                    onChange={(e) => handleChange('weekendEnd', e.target.value)}
                    disabled={!schedule.enabled}
                    InputLabelProps={{ shrink: true }}
                  />
                </Grid>
              </Grid>
            </Paper>
          </Grid>
        </Grid>
      </CardContent>
    </Card>
  );
}

export default ScheduleControl;
