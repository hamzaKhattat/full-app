import React, { useState } from 'react';
import { Box, TextField, Button, Paper, Typography } from '@mui/material';
import { PlayArrow } from '@mui/icons-material';
import api from '../services/api';

function CallGenExecutor({ parameters, onExecute }) {
  const [output, setOutput] = useState('');
  const [executing, setExecuting] = useState(false);

  const executeCommand = async (cmd) => {
    setExecuting(true);
    try {
      const response = await api.post('/cli/execute', { 
        command: cmd,
        parameters 
      });
      setOutput(response.data.output);
      onExecute?.(response.data);
    } catch (error) {
      setOutput(`Error: ${error.message}`);
    } finally {
      setExecuting(false);
    }
  };

  const commands = {
    start: `callgen start --profile ${parameters.profile || 'default'} --acd-min ${parameters.acdMin} --acd-max ${parameters.acdMax} --asr ${parameters.asr}`,
    stop: 'callgen stop',
    status: 'callgen status',
    stats: 'callgen stats'
  };

  return (
    <Box>
      <Paper sx={{ p: 2 }}>
        <Typography variant="h6">Command Executor</Typography>
        {Object.entries(commands).map(([key, cmd]) => (
          <Button
            key={key}
            onClick={() => executeCommand(cmd)}
            disabled={executing}
            sx={{ mr: 1, mt: 1 }}
          >
            {key.toUpperCase()}
          </Button>
        ))}
        
        {output && (
          <Paper sx={{ p: 2, mt: 2, bgcolor: 'grey.900', color: 'white' }}>
            <pre>{output}</pre>
          </Paper>
        )}
      </Paper>
    </Box>
  );
}

export default CallGenExecutor;
