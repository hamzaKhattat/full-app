const express = require('express');
const router = express.Router();
const bcrypt = require('bcryptjs');
const jwt = require('jsonwebtoken');
const db = require('../src/database');

router.post('/login', async (req, res) => {
  const { username, password } = req.body;
  
  console.log(`Login attempt: ${username}`);
  
  try {
    const result = await db.query('SELECT * FROM users WHERE username = ?', [username]);
    
    if (!result.rows || result.rows.length === 0) {
      console.log('User not found');
      return res.status(401).json({ error: 'Invalid credentials' });
    }
    
    const user = result.rows[0];
    console.log(`Found user: ${user.username}`);
    
    const validPassword = await bcrypt.compare(password, user.password);
    console.log(`Password valid: ${validPassword}`);
    
    if (!validPassword) {
      return res.status(401).json({ error: 'Invalid credentials' });
    }
    
    const token = jwt.sign(
      { id: user.id, username: user.username, role: user.role },
      'router-admin-secret-key-2024',
      { expiresIn: '24h' }
    );
    
    console.log('Login successful');
    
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
    console.error('Login error:', error);
    res.status(500).json({ error: 'Server error: ' + error.message });
  }
});

module.exports = router;
