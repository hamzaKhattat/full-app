const express = require('express');
const router = express.Router();
const cmdExecutor = require('../src/commandExecutor');

router.get('/status', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('module2 status', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.get('/monitor', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('module2 monitor', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/test', async (req, res) => {
  const { ani, dnis } = req.body;
  try {
    const result = await cmdExecutor.execute(`module2 test ${ani} ${dnis}`);
    res.json({ result });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/validate', async (req, res) => {
  const { did } = req.body;
  try {
    const result = await cmdExecutor.execute(`module2 validate ${did}`);
    res.json({ result });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

module.exports = router;
