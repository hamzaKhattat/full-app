const express = require('express');
const router = express.Router();
const db = require('../src/database');

router.get('/', async (req, res) => {
  try {
    const settings = {
      system: {
        version: '3.0.0',
        mode: 'production',
        database: process.env.DB_TYPE
      },
      limits: {
        maxProviders: 1000,
        maxRoutes: 10000,
        maxDIDs: 100000
      }
    };
    res.json(settings);
  } catch (error) {
    res.status(500).json({ error: error.message });
  }
});

module.exports = router;
