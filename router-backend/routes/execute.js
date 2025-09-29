const express = require('express');
const router = express.Router();
const { exec } = require('child_process');
const util = require('util');
const execPromise = util.promisify(exec);

router.post('/execute', async (req, res) => {
  try {
    const { command } = req.body;
    
    // Security: whitelist allowed commands
    const allowedCommands = ['callgen', 'router'];
    const cmdParts = command.split(' ');
    
    if (!allowedCommands.includes(cmdParts[0])) {
      return res.status(403).json({ 
        error: 'Command not allowed',
        output: `Only ${allowedCommands.join(', ')} commands are permitted`
      });
    }
    
    console.log('Executing command:', command);
    
    const { stdout, stderr } = await execPromise(command, {
      timeout: 30000, // 30 second timeout
      maxBuffer: 1024 * 1024 * 10 // 10MB buffer
    });
    
    const output = stdout || stderr || 'Command executed successfully';
    
    res.json({ 
      success: !stderr || stderr.length === 0,
      output,
      command 
    });
    
  } catch (error) {
    console.error('Command execution failed:', error);
    res.status(500).json({ 
      error: error.message,
      output: error.stderr || error.stdout || 'Command failed'
    });
  }
});

module.exports = router;
