const db = require('../src/database');
const cmdExecutor = require('../src/commandExecutor');

class ProvidersController {
  async getAll(req, res) {
    try {
      // Get from database for full details
      const result = await db.query('SELECT * FROM providers WHERE active = true ORDER BY name');
      
      // Also get status from router
      const routerStatus = await cmdExecutor.execute('provider list', true);
      
      // Merge data
      const providers = result.rows.map(provider => {
        const status = routerStatus.find(s => s.name === provider.name);
        return { ...provider, ...status };
      });
      
      res.json(providers);
    } catch (error) {
      res.status(500).json({ error: error.message });
    }
  }

  async getById(req, res) {
    try {
      const result = await db.query('SELECT * FROM providers WHERE id = $1', [req.params.id]);
      if (result.rows.length === 0) {
        return res.status(404).json({ error: 'Provider not found' });
      }
      res.json(result.rows[0]);
    } catch (error) {
      res.status(500).json({ error: error.message });
    }
  }

  async create(req, res) {
    const { name, host, port, role, auth_type, auth_data, codecs, use_tls, capacity } = req.body;
    
    try {
      // Execute router command
      const auth = auth_type === 'ip' ? `ip:${auth_data}` : `user:${auth_data}`;
      const tls = use_tls ? 'yes' : 'no';
      const codecList = codecs || 'PCMU,PCMA,G729';
      
      await cmdExecutor.execute(
        `provider add ${name} ${host}:${port} ${role} ${capacity} ${auth} ${codecList} ${tls}`
      );
      
      // Get the created provider from database
      const result = await db.query('SELECT * FROM providers WHERE name = $1', [name]);
      
      res.status(201).json(result.rows[0]);
    } catch (error) {
      res.status(500).json({ error: error.message });
    }
  }

  async update(req, res) {
    const { id } = req.params;
    const updates = req.body;
    
    try {
      // Update in database
      const fields = Object.keys(updates).map((key, i) => `${key} = $${i + 2}`).join(', ');
      const values = [id, ...Object.values(updates)];
      
      const result = await db.query(
        `UPDATE providers SET ${fields} WHERE id = $1 RETURNING *`,
        values
      );
      
      if (result.rows.length === 0) {
        return res.status(404).json({ error: 'Provider not found' });
      }
      
      // Reload provider in router
      await cmdExecutor.execute('provider reload');
      
      res.json(result.rows[0]);
    } catch (error) {
      res.status(500).json({ error: error.message });
    }
  }

  async delete(req, res) {
    const { id } = req.params;
    
    try {
      // Get provider name
      const provider = await db.query('SELECT name FROM providers WHERE id = $1', [id]);
      if (provider.rows.length === 0) {
        return res.status(404).json({ error: 'Provider not found' });
      }
      
      // Delete from router
      await cmdExecutor.execute(`provider delete ${provider.rows[0].name}`);
      
      res.json({ message: 'Provider deleted successfully' });
    } catch (error) {
      res.status(500).json({ error: error.message });
    }
  }

  async testConnection(req, res) {
    const { id } = req.params;
    
    try {
      const provider = await db.query('SELECT name FROM providers WHERE id = $1', [id]);
      if (provider.rows.length === 0) {
        return res.status(404).json({ error: 'Provider not found' });
      }
      
      const result = await cmdExecutor.execute(`provider test ${provider.rows[0].name}`);
      res.json({ result });
    } catch (error) {
      res.status(500).json({ error: error.message });
    }
  }
}

module.exports = new ProvidersController();
