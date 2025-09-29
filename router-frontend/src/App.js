import React from 'react';
import { Routes, Route, Navigate } from 'react-router-dom';
import { ThemeProvider, createTheme } from '@mui/material/styles';
import CssBaseline from '@mui/material/CssBaseline';

import Layout from './layouts/MainLayout';
import Login from './pages/Login';
import Dashboard from './pages/Dashboard';
import Providers from './pages/Providers';
import DIDs from './pages/DIDs';
import RoutesPage from './pages/Routes';
import Calls from './pages/Calls';
import Validation from './pages/Validation';
import Logs from './pages/Logs';
import Settings from './pages/Settings';
import CallGenProviders from './pages/CallGenProviders';
import Schedules from './pages/Schedules';
import Reports from './pages/Reports';
import { useAuth } from './context/AuthContext';

const theme = createTheme({
  palette: {
    primary: {
      main: '#1976d2',
    },
    secondary: {
      main: '#dc004e',
    },
  },
});

function App() {
  const { isAuthenticated } = useAuth();

  return (
    <ThemeProvider theme={theme}>
      <CssBaseline />
      <Routes>
        <Route path="/login" element={!isAuthenticated ? <Login /> : <Navigate to="/" />} />
        <Route element={isAuthenticated ? <Layout /> : <Navigate to="/login" />}>
          <Route path="/" element={<Dashboard />} />
          <Route path="/providers" element={<Providers />} />
          <Route path="/dids" element={<DIDs />} />
          <Route path="/routes" element={<RoutesPage />} />
          <Route path="/calls" element={<Calls />} />
          <Route path="/validation" element={<Validation />} />
          <Route path="/callgen-providers" element={<CallGenProviders />} />
          <Route path="/schedules" element={<Schedules />} />
          <Route path="/reports" element={<Reports />} />
          <Route path="/logs" element={<Logs />} />
          <Route path="/settings" element={<Settings />} />
        </Route>
      </Routes>
    </ThemeProvider>
  );
}

export default App;
