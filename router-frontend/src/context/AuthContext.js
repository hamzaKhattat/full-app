import React, { createContext, useState, useContext, useEffect } from 'react';
import api from '../services/api';

const AuthContext = createContext();

export const useAuth = () => useContext(AuthContext);

export const AuthProvider = ({ children }) => {
  const [user, setUser] = useState(null);
  const [isAuthenticated, setIsAuthenticated] = useState(false);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    const token = localStorage.getItem('token');
    if (token) {
      api.defaults.headers.common['Authorization'] = `Bearer ${token}`;
      setIsAuthenticated(true);
    }
    setLoading(false);
  }, []);

  const login = async (username, password) => {
    try {
      console.log('AuthContext: Making login request to /auth/login');
      
      const response = await api.post('/auth/login', { username, password });
      console.log('AuthContext: Login response received:', response.data);
      
      const { token, user } = response.data;
      
      if (!token) {
        console.error('AuthContext: No token in response');
        return { success: false, error: 'No token received from server' };
      }
      
      localStorage.setItem('token', token);
      api.defaults.headers.common['Authorization'] = `Bearer ${token}`;
      
      setUser(user);
      setIsAuthenticated(true);
      
      console.log('AuthContext: Login successful');
      return { success: true };
    } catch (error) {
      console.error('AuthContext: Login error:', error);
      
      if (error.response) {
        console.error('AuthContext: Error response:', error.response.data);
        return { 
          success: false, 
          error: error.response.data?.error || `Server error: ${error.response.status}` 
        };
      } else if (error.request) {
        console.error('AuthContext: No response from server');
        return { 
          success: false, 
          error: 'Cannot connect to server. Is the backend running on port 5000?' 
        };
      } else {
        console.error('AuthContext: Request setup error');
        return { 
          success: false, 
          error: error.message || 'Unknown error occurred' 
        };
      }
    }
  };

  const logout = () => {
    localStorage.removeItem('token');
    delete api.defaults.headers.common['Authorization'];
    setUser(null);
    setIsAuthenticated(false);
  };

  if (loading) {
    return <div>Loading...</div>;
  }

  return (
    <AuthContext.Provider value={{ user, isAuthenticated, login, logout }}>
      {children}
    </AuthContext.Provider>
  );
};
