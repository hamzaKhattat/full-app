import React, { useState } from 'react';
import { Outlet, useNavigate, useLocation } from 'react-router-dom';
import {
  AppBar, Box, Drawer, IconButton, List, ListItem, ListItemIcon,
  ListItemText, Toolbar, Typography, Divider, Avatar, Menu, MenuItem,
  ListSubheader, Collapse
} from '@mui/material';
import {
  Menu as MenuIcon, Dashboard, Router, Storage, Phone, Security, 
  Assignment, Settings, ExitToApp, CallSplit, PlayArrow, Schedule,
  BarChart, ExpandLess, ExpandMore, Hub
} from '@mui/icons-material';
import { useAuth } from '../context/AuthContext';

const drawerWidth = 260;

function MainLayout() {
  const [mobileOpen, setMobileOpen] = useState(false);
  const [anchorEl, setAnchorEl] = useState(null);
  const [routerOpen, setRouterOpen] = useState(true);
  const [callgenOpen, setCallgenOpen] = useState(true);
  const navigate = useNavigate();
  const location = useLocation();
  const { user, logout } = useAuth();

  const handleDrawerToggle = () => {
    setMobileOpen(!mobileOpen);
  };

  const handleProfileMenu = (event) => {
    setAnchorEl(event.currentTarget);
  };

  const handleProfileClose = () => {
    setAnchorEl(null);
  };

  const handleLogout = () => {
    logout();
    navigate('/login');
  };

  const drawer = (
    <div>
      <Toolbar>
        <Typography variant="h6" noWrap component="div">
          Router & CallGen
        </Typography>
      </Toolbar>
      <Divider />
      <List>
        <ListItem
          button
          onClick={() => navigate('/')}
          selected={location.pathname === '/'}
          sx={{
            '&.Mui-selected': {
              backgroundColor: 'primary.main',
              color: 'white',
              '& .MuiListItemIcon-root': { color: 'white' },
            },
          }}
        >
          <ListItemIcon><Dashboard /></ListItemIcon>
          <ListItemText primary="Dashboard" />
        </ListItem>
        
        <ListSubheader>FreeSWITCH Router</ListSubheader>
        <ListItem button onClick={() => setRouterOpen(!routerOpen)}>
          <ListItemIcon><Router /></ListItemIcon>
          <ListItemText primary="Router System" />
          {routerOpen ? <ExpandLess /> : <ExpandMore />}
        </ListItem>
        <Collapse in={routerOpen} timeout="auto" unmountOnExit>
          <List component="div" disablePadding>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/providers')}
              selected={location.pathname === '/providers'}
            >
              <ListItemIcon><Storage /></ListItemIcon>
              <ListItemText primary="Providers" />
            </ListItem>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/dids')}
              selected={location.pathname === '/dids'}
            >
              <ListItemIcon><Phone /></ListItemIcon>
              <ListItemText primary="DIDs" />
            </ListItem>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/routes')}
              selected={location.pathname === '/routes'}
            >
              <ListItemIcon><Hub /></ListItemIcon>
              <ListItemText primary="Routes" />
            </ListItem>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/validation')}
              selected={location.pathname === '/validation'}
            >
              <ListItemIcon><Security /></ListItemIcon>
              <ListItemText primary="Validation" />
            </ListItem>
          </List>
        </Collapse>

        <ListSubheader>Call Generator</ListSubheader>
        <ListItem button onClick={() => setCallgenOpen(!callgenOpen)}>
          <ListItemIcon><PlayArrow /></ListItemIcon>
          <ListItemText primary="CallGen System" />
          {callgenOpen ? <ExpandLess /> : <ExpandMore />}
        </ListItem>
        <Collapse in={callgenOpen} timeout="auto" unmountOnExit>
          <List component="div" disablePadding>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/calls')}
              selected={location.pathname === '/calls'}
            >
              <ListItemIcon><CallSplit /></ListItemIcon>
              <ListItemText primary="Active Calls" />
            </ListItem>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/callgen-providers')}
              selected={location.pathname === '/callgen-providers'}
            >
              <ListItemIcon><Storage /></ListItemIcon>
              <ListItemText primary="CallGen Providers" />
            </ListItem>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/schedules')}
              selected={location.pathname === '/schedules'}
            >
              <ListItemIcon><Schedule /></ListItemIcon>
              <ListItemText primary="Schedules" />
            </ListItem>
            <ListItem
              button
              sx={{ pl: 4 }}
              onClick={() => navigate('/reports')}
              selected={location.pathname === '/reports'}
            >
              <ListItemIcon><BarChart /></ListItemIcon>
              <ListItemText primary="Reports" />
            </ListItem>
          </List>
        </Collapse>

        <Divider sx={{ my: 1 }} />
        <ListItem
          button
          onClick={() => navigate('/logs')}
          selected={location.pathname === '/logs'}
        >
          <ListItemIcon><Assignment /></ListItemIcon>
          <ListItemText primary="System Logs" />
        </ListItem>
        <ListItem
          button
          onClick={() => navigate('/settings')}
          selected={location.pathname === '/settings'}
        >
          <ListItemIcon><Settings /></ListItemIcon>
          <ListItemText primary="Settings" />
        </ListItem>
      </List>
    </div>
  );

  return (
    <Box sx={{ display: 'flex' }}>
      <AppBar
        position="fixed"
        sx={{
          width: { sm: `calc(100% - ${drawerWidth}px)` },
          ml: { sm: `${drawerWidth}px` },
        }}
      >
        <Toolbar>
          <IconButton
            color="inherit"
            edge="start"
            onClick={handleDrawerToggle}
            sx={{ mr: 2, display: { sm: 'none' } }}
          >
            <MenuIcon />
          </IconButton>
          <Typography variant="h6" noWrap component="div" sx={{ flexGrow: 1 }}>
            FreeSWITCH Router & Call Generator Management
          </Typography>
          <IconButton onClick={handleProfileMenu} color="inherit">
            <Avatar>{user?.username?.charAt(0).toUpperCase()}</Avatar>
          </IconButton>
          <Menu
            anchorEl={anchorEl}
            open={Boolean(anchorEl)}
            onClose={handleProfileClose}
          >
            <MenuItem onClick={handleLogout}>
              <ExitToApp sx={{ mr: 1 }} /> Logout
            </MenuItem>
          </Menu>
        </Toolbar>
      </AppBar>
      <Box
        component="nav"
        sx={{ width: { sm: drawerWidth }, flexShrink: { sm: 0 } }}
      >
        <Drawer
          variant="temporary"
          open={mobileOpen}
          onClose={handleDrawerToggle}
          ModalProps={{ keepMounted: true }}
          sx={{
            display: { xs: 'block', sm: 'none' },
            '& .MuiDrawer-paper': { boxSizing: 'border-box', width: drawerWidth },
          }}
        >
          {drawer}
        </Drawer>
        <Drawer
          variant="permanent"
          sx={{
            display: { xs: 'none', sm: 'block' },
            '& .MuiDrawer-paper': { boxSizing: 'border-box', width: drawerWidth },
          }}
          open
        >
          {drawer}
        </Drawer>
      </Box>
      <Box
        component="main"
        sx={{
          flexGrow: 1,
          p: 3,
          width: { sm: `calc(100% - ${drawerWidth}px)` },
          mt: 8,
        }}
      >
        <Outlet />
      </Box>
    </Box>
  );
}

export default MainLayout;
