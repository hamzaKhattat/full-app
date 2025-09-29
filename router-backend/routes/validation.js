const express = require('express');
const router = express.Router();
const cmdExecutor = require('../src/commandExecutor');

router.get('/status', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('validation status', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.get('/stats', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('validation stats', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.get('/events', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('validation events', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.get('/rules', async (req, res) => {
  try {
    const result = await cmdExecutor.execute('validation rules', true);
    res.json(result);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/rules', async (req, res) => {
  const { rule_name, rule_type, pattern, action } = req.body;
  try {
    await cmdExecutor.execute(
      `validation rules add --rule-name ${rule_name} --rule-type ${rule_type} --pattern "${pattern}" --action ${action}`
    );
    res.status(201).json({ message: 'Rule added successfully' });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

router.post('/test', async (req, res) => {
  const { ani, dnis } = req.body;
  try {
    const result = await cmdExecutor.execute(`validation test --ani ${ani} --dnis ${dnis}`);
    res.json({ result });
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

module.exports = router;
