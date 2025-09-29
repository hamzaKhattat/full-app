const { exec } = require('child_process');
const util = require('util');
const execPromise = util.promisify(exec);

const ROUTER_BINARY = process.env.ROUTER_BINARY || 'router';

class CommandExecutor {
  async execute(command, parseJson = false) {
    try {
      const fullCommand = `${ROUTER_BINARY} ${command}`;
      console.log(`Executing: ${fullCommand}`);
      
      const { stdout, stderr } = await execPromise(fullCommand);
      
      if (stderr && !stderr.includes('WARNING')) {
        throw new Error(stderr);
      }
      
      if (parseJson && stdout) {
        try {
          return JSON.parse(stdout);
        } catch {
          return this.parseOutput(stdout);
        }
      }
      
      return stdout;
    } catch (error) {
      console.error(`Command failed: ${error.message}`);
      throw error;
    }
  }

  parseOutput(output) {
    // Parse tabular output to JSON
    const lines = output.trim().split('\n');
    const result = [];
    let headers = [];
    let dataStarted = false;

    for (const line of lines) {
      if (line.includes('----')) {
        dataStarted = true;
        continue;
      }
      
      const cells = line.split(/\s{2,}/).map(s => s.trim()).filter(s => s);
      
      if (!dataStarted && cells.length > 0) {
        headers = cells.map(h => h.toLowerCase().replace(/\s+/g, '_'));
      } else if (dataStarted && cells.length > 0) {
        const row = {};
        cells.forEach((cell, i) => {
          if (headers[i]) {
            row[headers[i]] = cell;
          }
        });
        result.push(row);
      }
    }
    
    return result;
  }
}

module.exports = new CommandExecutor();
