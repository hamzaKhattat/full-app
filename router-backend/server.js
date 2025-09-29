const express = require('express');
const cors = require('cors');
const bodyParser = require('body-parser');
const bcrypt = require('bcryptjs');
const jwt = require('jsonwebtoken');
const { Pool } = require('pg');
const path = require('path');
const { exec, spawn } = require('child_process');
const util = require('util');
const fs = require('fs');
const execPromise = util.promisify(exec);

const app = express();

// Middleware
app.use(cors({
  origin: 'http://localhost:3000',
  credentials: true
}));
app.use(bodyParser.json());
app.use(bodyParser.urlencoded({ extended: true }));

// PostgreSQL Database Connections
const routerDB = new Pool({
  host: 'localhost',
  port: 5432,
  database: 'router_db',
  user: 'router',
  password: 'router123',
});

const callgenDB = new Pool({
  host: 'localhost',
  port: 5432,
  database: 'callgen_db',
  user: 'callgen',
  password: 'callgen123',
});

// CLI Command Executors
const ROUTER_BINARY = process.env.ROUTER_BINARY || 'router';
const CALLGEN_BINARY = process.env.CALLGEN_BINARY || 'callgen';

class CLIExecutor {
  async executeRouter(command) {
    try {
      const { stdout, stderr } = await execPromise(`${ROUTER_BINARY} ${command}`);
      return { success: true, output: stdout, error: stderr };
    } catch (error) {
      return { success: false, output: '', error: error.message };
    }
  }

  async executeCallgen(command) {
    try {
      const { stdout, stderr } = await execPromise(`${CALLGEN_BINARY} ${command}`);
      return { success: true, output: stdout, error: stderr };
    } catch (error) {
      return { success: false, output: '', error: error.message };
    }
  }

  parseTableOutput(output) {
    const lines = output.trim().split('\n');
    const result = [];
    let headers = [];
    let dataStarted = false;

    for (const line of lines) {
      if (line.includes('----') || line.includes('===')) {
        dataStarted = true;
        continue;
      }
      
      const cells = line.split(/\s{2,}|\t/).map(s => s.trim()).filter(s => s);
      
      if (!dataStarted && cells.length > 0) {
        headers = cells.map(h => h.toLowerCase().replace(/\s+/g, '_'));
      } else if (dataStarted && cells.length > 0 && !line.startsWith('#')) {
        const row = {};
        cells.forEach((cell, i) => {
          if (headers[i]) {
            row[headers[i]] = cell;
          }
        });
        if (Object.keys(row).length > 0) {
          result.push(row);
        }
      }
    }
    
    return result;
  }
}

const cli = new CLIExecutor();

// Test connections
routerDB.connect().then(() => console.log('Connected to router_db')).catch(err => console.error('Router DB error:', err));
callgenDB.connect().then(() => console.log('Connected to callgen_db')).catch(err => console.error('CallGen DB error:', err));

// Create admin user
const createAdminUser = async () => {
  try {
    const checkUser = await routerDB.query('SELECT * FROM users WHERE username = $1', ['admin']);
    if (checkUser.rows.length === 0) {
      const hashedPassword = await bcrypt.hash('admin123', 10);
      await routerDB.query(
        'INSERT INTO users (username, password, email, role) VALUES ($1, $2, $3, $4)',
        ['admin', hashedPassword, 'admin@router.local', 'admin']
      );
      console.log('Admin user created');
    }
  } catch (error) {
    console.error('Error creating admin user:', error);
  }
};
createAdminUser();

// ==================== AUTHENTICATION ====================

app.post('/api/auth/login', async (req, res) => {
  const { username, password } = req.body;
  
  try {
    const result = await routerDB.query('SELECT * FROM users WHERE username = $1', [username]);
    
    if (result.rows.length === 0) {
      return res.status(401).json({ error: 'Invalid credentials' });
    }
    
    const user = result.rows[0];
    const validPassword = await bcrypt.compare(password, user.password);
    
    if (!validPassword) {
      return res.status(401).json({ error: 'Invalid credentials' });
    }
    
    const token = jwt.sign(
      { id: user.id, username: user.username, role: user.role },
      'router-admin-secret-key-2024',
      { expiresIn: '24h' }
    );
    
    res.json({
      success: true,
      token,
      user: {
        id: user.id,
        username: user.username,
        email: user.email,
        role: user.role
      }
    });
  } catch (error) {
    res.status(500).json({ error: 'Authentication failed' });
  }
});

// ==================== ROUTER MANAGEMENT ====================

app.get('/api/providers', async (req, res) => {
  try {
    const result = await routerDB.query('SELECT * FROM providers WHERE active = true ORDER BY name');
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/providers', async (req, res) => {
  const { name, host, port = 5060, role, capacity, authType, authData, codecs, tls } = req.body;
  
  try {
    const authParam = authType === 'ip' ? 'ip' : 'user';
    const tlsOption = tls ? 'yes' : 'no';
    const codecList = codecs || 'PCMU,PCMA,G729';
    
    const command = `provider add ${name} ${host}:${port} ${role} ${capacity} ${authParam} ${authData || ''} ${codecList} ${tlsOption}`;
    const result = await cli.executeRouter(command);
    
    if (result.success) {
      res.json({ success: true, message: 'Provider added successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.delete('/api/providers/:name', async (req, res) => {
  try {
    const result = await cli.executeRouter(`provider delete ${req.params.name}`);
    if (result.success) {
      res.json({ success: true, message: 'Provider deleted successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/routes', async (req, res) => {
  try {
    const result = await routerDB.query(`
      SELECT r.*, 
        p1.name as origin_name,
        p2.name as intermediate_name,
        p3.name as final_name
      FROM routes r
      LEFT JOIN providers p1 ON r.origin_provider_id = p1.id
      LEFT JOIN providers p2 ON r.intermediate_provider_id = p2.id
      LEFT JOIN providers p3 ON r.final_provider_id = p3.id
      WHERE r.active = true
      ORDER BY r.priority DESC, r.name
    `);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/routes', async (req, res) => {
  const { name, origin, intermediate, final, pattern, priority } = req.body;
  
  try {
    const command = `route add ${name} ${origin} ${intermediate} ${final} "${pattern}" ${priority}`;
    const result = await cli.executeRouter(command);
    
    if (result.success) {
      res.json({ success: true, message: 'Route added successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/dids', async (req, res) => {
  try {
    const { provider, status } = req.query;
    let query = `
      SELECT d.*, p.name as provider_name 
      FROM dids d 
      LEFT JOIN providers p ON d.provider_id = p.id 
      WHERE d.active = true
    `;
    const params = [];
    
    if (provider) {
      params.push(provider);
      query += ` AND p.name = $${params.length}`;
    }
    if (status === 'available') {
      query += ' AND d.in_use = false';
    } else if (status === 'in_use') {
      query += ' AND d.in_use = true';
    }
    
    query += ' ORDER BY d.did';
    
    const result = await routerDB.query(query, params);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

// ==================== CALL GENERATOR MANAGEMENT ====================

app.get('/api/callgen/status', async (req, res) => {
  try {
    const result = await cli.executeCallgen('status');
    res.json({ output: result.output, success: result.success });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/callgen/start', async (req, res) => {
  const options = req.body;
  
  try {
    let command = 'start';
    
    if (options.profile) command += ` --profile "${options.profile}"`;
    if (options.country) command += ` --country "${options.country}"`;
    if (options.carrier) command += ` --carrier "${options.carrier}"`;
    if (options.acdMin) command += ` --acd-min ${options.acdMin}`;
    if (options.acdMax) command += ` --acd-max ${options.acdMax}`;
    if (options.asr) command += ` --asr ${options.asr}`;
    if (options.minCalls) command += ` --min-calls ${options.minCalls}`;
    if (options.maxCalls) command += ` --max-calls ${options.maxCalls}`;
    if (options.increaseRate) command += ` --increase-rate ${options.increaseRate}`;
    if (options.decreaseRate) command += ` --decrease-rate ${options.decreaseRate}`;
    if (options.autopilot) command += ` --autopilot ${options.autopilot ? 'on' : 'off'}`;
    if (options.providerB) command += ` --provider-b "${options.providerB}"`;
    
    const result = await cli.executeCallgen(command);
    
    if (result.success) {
      res.json({ success: true, message: 'Call generation started successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/callgen/stop', async (req, res) => {
  try {
    const result = await cli.executeCallgen('stop');
    if (result.success) {
      res.json({ success: true, message: 'Call generation stopped successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/callgen/providers', async (req, res) => {
  try {
    const result = await cli.executeCallgen('provider list');
    const providers = cli.parseTableOutput(result.output);
    res.json(providers);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/callgen/providers', async (req, res) => {
  const { providerName, host, port, authType, authUsername, authPassword, codecs } = req.body;
  
  try {
    let command = `provider add --provider-name "${providerName}" --host "${host}"`;
    if (port) command += ` --port ${port}`;
    if (authType) command += ` --auth-type "${authType}"`;
    if (authUsername) command += ` --auth-username "${authUsername}"`;
    if (authPassword) command += ` --auth-password "${authPassword}"`;
    if (codecs) command += ` --codecs "${codecs}"`;
    
    const result = await cli.executeCallgen(command);
    
    if (result.success) {
      res.json({ success: true, message: 'CallGen provider added successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/callgen/schedules', async (req, res) => {
  try {
    const result = await cli.executeCallgen('schedule list');
    const schedules = cli.parseTableOutput(result.output);
    res.json(schedules);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/callgen/schedules', async (req, res) => {
  const { scheduleName, dayType, startTime, endTime, scheduleCountry, scheduleCarrier } = req.body;
  
  try {
    let command = `schedule add --schedule-name "${scheduleName}" --day-type "${dayType}" --start-time "${startTime}" --end-time "${endTime}"`;
    if (scheduleCountry) command += ` --schedule-country "${scheduleCountry}"`;
    if (scheduleCarrier) command += ` --schedule-carrier "${scheduleCarrier}"`;
    
    const result = await cli.executeCallgen(command);
    
    if (result.success) {
      res.json({ success: true, message: 'Schedule added successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.post('/api/callgen/load-csv', async (req, res) => {
  const { csvFile, provider, country } = req.body;
  
  try {
    let command = `load-csv --csv-file "${csvFile}"`;
    if (provider) command += ` --provider "${provider}"`;
    if (country) command += ` --country "${country}"`;
    
    const result = await cli.executeCallgen(command);
    
    if (result.success) {
      res.json({ success: true, message: 'CSV loaded successfully' });
    } else {
      res.status(500).json({ error: result.error });
    }
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/callgen/reports', async (req, res) => {
  const { startDate, endDate, provider, country, carrier } = req.query;
  
  try {
    let command = 'report';
    if (startDate) command += ` --start-date "${startDate}"`;
    if (endDate) command += ` --end-date "${endDate}"`;
    if (provider) command += ` --provider "${provider}"`;
    if (country) command += ` --country "${country}"`;
    if (carrier) command += ` --carrier "${carrier}"`;
    
    const result = await cli.executeCallgen(command);
    res.json({ output: result.output, success: result.success });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

// ==================== ACTIVE CALLS & MONITORING ====================

app.get('/api/calls', async (req, res) => {
  try {
    const result = await callgenDB.query(`
      SELECT * FROM call_records 
      WHERE status IN ('active', 'routing', 'connected')
      ORDER BY created_at DESC LIMIT 100
    `);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/calls/history', async (req, res) => {
  try {
    const { limit = 100, offset = 0 } = req.query;
    const result = await callgenDB.query(`
      SELECT cr.*, p.name as provider_name 
      FROM call_records cr
      LEFT JOIN providers p ON cr.provider_id::text = p.uuid
      ORDER BY cr.created_at DESC
      LIMIT $1 OFFSET $2
    `, [limit, offset]);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

// ==================== LOGS MANAGEMENT ====================

app.get('/api/logs/sources', (req, res) => {
  const logSources = [
    { name: 'Network Traffic', id: 'tcpdump', description: 'Live network capture on ens37', type: 'live' },
    { name: 'FreeSWITCH Log', id: 'freeswitch', file: '/var/log/freeswitch/freeswitch.log', description: 'FreeSWITCH system log', type: 'file' },
    { name: 'Router Log', id: 'router', file: '/root/freeswitch-router/logs/router.log', description: 'Router application log', type: 'file' },
    { name: 'Call Generator Logs', id: 'callgen', file: '/var/log/callgen/*.log', description: 'Call generation logs', type: 'glob' }
  ];
  res.json(logSources);
});

app.get('/api/logs/read/:sourceId', async (req, res) => {
  const { sourceId } = req.params;
  const { lines = 100 } = req.query;
  
  try {
    let content = '';
    
    switch (sourceId) {
      case 'freeswitch':
        if (fs.existsSync('/var/log/freeswitch/freeswitch.log')) {
          const { stdout } = await execPromise(`tail -n ${lines} /var/log/freeswitch/freeswitch.log`);
          content = stdout;
        } else {
          content = 'FreeSWITCH log file not found';
        }
        break;
      case 'router':
        if (fs.existsSync('/root/freeswitch-router/logs/router.log')) {
          const { stdout } = await execPromise(`tail -n ${lines} /root/freeswitch-router/logs/router.log`);
          content = stdout;
        } else {
          content = 'Router log file not found';
        }
        break;
      case 'callgen':
        try {
          const { stdout } = await execPromise(`find /var/log/callgen -name "*.log" -exec tail -n ${lines} {} + 2>/dev/null || echo "No call generator logs found"`);
          content = stdout;
        } catch (error) {
          content = 'Call generator logs directory not accessible';
        }
        break;
      default:
        content = 'Unknown log source';
    }
    
    res.json({ content, timestamp: new Date().toISOString() });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

// ==================== DASHBOARD & STATISTICS ====================

app.get('/api/dashboard/stats', async (req, res) => {
  try {
    const [providerCount, didStats, routeCount, callCount] = await Promise.all([
      routerDB.query('SELECT COUNT(*) as count FROM providers WHERE active = true'),
      routerDB.query(`
        SELECT 
          COUNT(*) as total, 
          COUNT(CASE WHEN in_use = true THEN 1 END) as in_use,
          COUNT(CASE WHEN in_use = false THEN 1 END) as available
        FROM dids WHERE active = true
      `),
      routerDB.query('SELECT COUNT(*) as count FROM routes WHERE active = true'),
      callgenDB.query('SELECT COUNT(*) as count FROM call_records WHERE status IN (\'active\', \'routing\', \'connected\')').catch(() => ({ rows: [{ count: 0 }] }))
    ]);

    const stats = {
      providers: parseInt(providerCount.rows[0].count),
      dids: {
        total: parseInt(didStats.rows[0].total || 0),
        in_use: parseInt(didStats.rows[0].in_use || 0),
        available: parseInt(didStats.rows[0].available || 0)
      },
      routes: parseInt(routeCount.rows[0].count),
      activeCalls: parseInt(callCount.rows[0].count)
    };

    res.json(stats);
  } catch (error) {
    console.error('Dashboard stats error:', error);
    res.status(500).json({ error: error.message });
  }
});

app.get('/api/dashboard/charts', async (req, res) => {
  try {
    // Get actual call data from the last 24 hours
    const result = await callgenDB.query(`
      SELECT 
        DATE_TRUNC('hour', created_at) as hour,
        COUNT(*) as calls,
        COUNT(CASE WHEN status = 'completed' THEN 1 END) as successful,
        COUNT(CASE WHEN status = 'failed' THEN 1 END) as failed
      FROM call_records
      WHERE created_at > NOW() - INTERVAL '24 hours'
      GROUP BY DATE_TRUNC('hour', created_at)
      ORDER BY hour
    `).catch(() => ({ rows: [] }));
    
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

// Health check
app.get('/api/health', (req, res) => {
  res.json({ 
    status: 'OK', 
    databases: ['router_db', 'callgen_db'],
    timestamp: new Date().toISOString(),
    systems: ['FreeSWITCH Router', 'Call Generator', 'Logs']
  });
});

app.use((req, res) => {
  res.status(404).json({ error: 'Route not found: ' + req.path });
});

const PORT = 5000;
app.listen(PORT, () => {
  console.log(`Unified Router & CallGen Admin Backend running on port ${PORT}`);
  console.log('Databases: router_db, callgen_db');
  console.log('Systems: FreeSWITCH Router CLI, Call Generator CLI, Logs');
});

// Add execute route
const executeRouter = require('./routes/execute');
app.use('/api', executeRouter);
