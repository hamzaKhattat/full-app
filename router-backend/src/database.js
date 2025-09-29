const sqlite3 = require('sqlite3').verbose();
const bcrypt = require('bcryptjs');
const path = require('path');

class Database {
  constructor() {
    const dbPath = path.join(__dirname, '..', 'router.db');
    console.log('SQLite database path:', dbPath);
    
    this.db = new sqlite3.Database(dbPath, (err) => {
      if (err) {
        console.error('SQLite connection error:', err);
      } else {
        console.log('Connected to SQLite database');
        this.initSQLite();
      }
    });
  }

  async query(text, params = []) {
    return new Promise((resolve, reject) => {
      this.db.all(text, params, (err, rows) => {
        if (err) {
          console.error('SQLite query error:', err);
          console.error('Query:', text);
          console.error('Params:', params);
          reject(err);
        } else {
          resolve({ rows });
        }
      });
    });
  }

  initSQLite() {
    const schema = `
      CREATE TABLE IF NOT EXISTS users (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        username TEXT UNIQUE NOT NULL,
        password TEXT NOT NULL,
        email TEXT,
        role TEXT DEFAULT 'admin',
        active INTEGER DEFAULT 1,
        created_at DATETIME DEFAULT CURRENT_TIMESTAMP
      );
    `;
    
    this.db.exec(schema, (err) => {
      if (err) {
        console.error('Schema creation failed:', err);
      } else {
        console.log('SQLite schema created successfully');
        this.createAdminUser();
      }
    });
  }

  async createAdminUser() {
    try {
      // First check if admin exists
      const checkQuery = 'SELECT COUNT(*) as count FROM users WHERE username = ?';
      this.db.get(checkQuery, ['admin'], async (err, row) => {
        if (err) {
          console.error('Error checking admin user:', err);
          return;
        }
        
        if (row.count === 0) {
          // Create admin user
          const hashedPassword = await bcrypt.hash('admin123', 10);
          const insertQuery = 'INSERT INTO users (username, password, email, role) VALUES (?, ?, ?, ?)';
          
          this.db.run(insertQuery, ['admin', hashedPassword, 'admin@router.local', 'admin'], function(err) {
            if (err) {
              console.error('Failed to create admin user:', err);
            } else {
              console.log('Admin user created successfully with ID:', this.lastID);
            }
          });
        } else {
          console.log('Admin user already exists');
        }
      });
    } catch (error) {
      console.error('Error in createAdminUser:', error);
    }
  }
}

module.exports = new Database();
