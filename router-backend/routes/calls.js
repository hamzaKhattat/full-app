const express = require('express');
const router = express.Router();
const cmdExecutor = require('../src/commandExecutor');
const db = require('../src/database');

router.get('/', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('calls list', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.get('/active', async (req, res) => {
  try {
    const result = await db.query(`
      SELECT * FROM call_records 
      WHERE status = 'active' OR status = 'routing'
      ORDER BY created_at DESC
    `);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.get('/history', async (req, res) => {
  try {
    const { limit = 100, offset = 0 } = req.query;
    const result = await db.query(`
      SELECT * FROM call_records 
      ORDER BY created_at DESC
      LIMIT $1 OFFSET $2
    `, [limit, offset]);
    res.json(result.rows);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/simulate', async (req, res) => {
  const { ani, dnis, provider } = req.body;
  try {
    await cmdExecutor.execute(`calls add ${ani} ${dnis} ${provider}`);
    res.json({ message: 'Call simulated successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

module.exports = router;
