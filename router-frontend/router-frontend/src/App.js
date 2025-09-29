import React from 'react';
import { BrowserRouter, Routes, Route, Navigate } from 'react-router-dom';
import { ThemeProvider, createTheme } from '@mui/material/styles';
import CssBaseline from '@mui/material/CssBaseline';
import { AuthProvider, useAuth } from './context/AuthContext';
import MainLayout from './layouts/MainLayout';
import Login from './pages/Login';
import Dashboard from './pages/Dashboard';
import Providers from './pages/Providers';
import DIDs from './pages/DIDs';
import Routes from './pages/Routes';
import Calls from './pages/Calls';
import CallGenerator from './pages/CallGenerator';
import CallGenProviders from './pages/CallGenProviders';
import Schedules from './pages/Schedules';
import Reports from './pages/Reports';
import Validation from './pages/Validation';
import Logs from './pages/Logs';
import Settings from './pages/Settings';

const theme = createTheme({
  palette: {
    mode: 'light',
    primary: { main: '#1976d2' },
    secondary: { main: '#dc004e' }
  }
});

function PrivateRoute({ children }) {
  const { isAuthenticated } = useAuth();
  return isAuthenticated ? children : <Navigate to="/login" />;
}

function App() {
  return (
    <ThemeProvider theme={theme}>
      <CssBaseline />
      <BrowserRouter>
        <AuthProvider>
          <Routes>
            <Route path="/login" element={<Login />} />
            <Route path="/" element={<PrivateRoute><MainLayout /></PrivateRoute>}>
              <Route index element={<Dashboard />} />
              <Route path="providers" element={<Providers />} />
              <Route path="dids" element={<DIDs />} />
              <Route path="routes" element={<Routes />} />
              <Route path="calls" element={<Calls />} />
              <Route path="callgen" element={<CallGenerator />} />
              <Route path="callgen-providers" element={<CallGenProviders />} />
              <Route path="schedules" element={<Schedules />} />
              <Route path="reports" element={<Reports />} />
              <Route path="validation" element={<Validation />} />
              <Route path="logs" element={<Logs />} />
              <Route path="settings" element={<Settings />} />
            </Route>
          </Routes>
        </AuthProvider>
      </BrowserRouter>
    </ThemeProvider>
  );
}

export default App;
