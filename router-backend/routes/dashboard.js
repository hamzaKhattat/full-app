const express = require('express');
const router = express.Router();

router.get('/stats', (req, res) => {
  const stats = {
    providers: 3,
    dids: { total: 150, in_use: 45, available: 105 },
    routes: 5,
    activeCalls: 12
  };
  res.json(stats);
});

module.exports = router;
