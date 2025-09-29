const express = require('express');
const router = express.Router();
const cmdExecutor = require('../src/commandExecutor');
const db = require('../src/database');

router.get('/', async (req, res) => {
  try {
    const result = await db.query(`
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

router.post('/', async (req, res) => {
  const { name, origin, intermediate, final, pattern, priority } = req.body;
  try {
    await cmdExecutor.execute(
      `route add ${name} ${origin} ${intermediate} ${final} '${pattern}' ${priority}`
    );
    res.status(201).json({ message: 'Route added successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/test', async (req, res) => {
  const { number } = req.body;
  try {
    const result = await cmdExecutor.execute(`route test ${number}`);
    res.json({ result });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.delete('/:id', async (req, res) => {
  try {
    const route = await db.query('SELECT name FROM routes WHERE id = $1', [req.params.id]);
    if (route.rows.length === 0) {
      return res.status(404).json({ error: 'Route not found' });
    }
    await cmdExecutor.execute(`route delete ${route.rows[0].name}`);
    res.json({ message: 'Route deleted successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

module.exports = router;
