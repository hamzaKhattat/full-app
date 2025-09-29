const express = require('express');
const router = express.Router();
const cmdExecutor = require('../src/commandExecutor');
const db = require('../src/database');
const multer = require('multer');
const upload = multer({ dest: 'public/uploads/' });

router.get('/', async (req, res) => {
  try {
    const { provider, status, country } = req.query;
    let query = 'SELECT d.*, p.name as provider_name FROM dids d LEFT JOIN providers p ON d.provider_id = p.id WHERE d.active = true';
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
    if (country) {
      params.push(country);
      query += ` AND d.country = $${params.length}`;
    }
    
    const result = await db.query(query, params);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/', async (req, res) => {
  const { did, country, provider } = req.body;
  try {
    await cmdExecutor.execute(`did add ${did} ${country} ${provider}`);
    res.status(201).json({ message: 'DID added successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/import', upload.single('file'), async (req, res) => {
  const { provider, country } = req.body;
  try {
    await cmdExecutor.execute(`did import ${req.file.path} ${provider} ${country}`);
    res.json({ message: 'DIDs imported successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.delete('/:id', async (req, res) => {
  try {
    const did = await db.query('SELECT did FROM dids WHERE id = $1', [req.params.id]);
    if (did.rows.length === 0) {
      return res.status(404).json({ error: 'DID not found' });
    }
    await cmdExecutor.execute(`did delete ${did.rows[0].did}`);
    res.json({ message: 'DID deleted successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/:id/release', async (req, res) => {
  try {
    const did = await db.query('SELECT did FROM dids WHERE id = $1', [req.params.id]);
    if (did.rows.length === 0) {
      return res.status(404).json({ error: 'DID not found' });
    }
    await cmdExecutor.execute(`did release ${did.rows[0].did}`);
    res.json({ message: 'DID released successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

module.exports = router;
