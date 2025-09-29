import { useState, useEffect, useCallback } from 'react';
import api from '../services/api';

export function useCallGenerator() {
  const [status, setStatus] = useState('idle');
  const [statistics, setStatistics] = useState({});
  const [parameters, setParameters] = useState({
    acdMin: 180,
    acdMax: 480,
    asr: 50,
    minCalls: 0,
    maxCalls: 500,
    increaseRate: 10,
    decreaseRate: 5
  });

  const fetchStatus = useCallback(async () => {
    try {
      const response = await api.get('/callgen/status');
      setStatus(response.data.status);
      setStatistics(response.data.statistics);
    } catch (error) {
      console.error('Failed to fetch status:', error);
    }
  }, []);

  const start = useCallback(async (params = parameters) => {
    try {
      const command = buildCommand('start', params);
      await api.post('/callgen/execute', { command });
      setStatus('running');
      return { success: true };
    } catch (error) {
      return { success: false, error: error.message };
    }
  }, [parameters]);

  const stop = useCallback(async () => {
    try {
      await api.post('/callgen/execute', { command: 'callgen stop' });
      setStatus('stopped');
      return { success: true };
    } catch (error) {
      return { success: false, error: error.message };
    }
  }, []);

  const buildCommand = (action, params) => {
    const args = [];
    args.push(`callgen ${action}`);
    
    if (params.acdMin) args.push(`--acd-min ${params.acdMin}`);
    if (params.acdMax) args.push(`--acd-max ${params.acdMax}`);
    if (params.asr) args.push(`--asr ${params.asr}`);
    if (params.minCalls) args.push(`--min-calls ${params.minCalls}`);
    if (params.maxCalls) args.push(`--max-calls ${params.maxCalls}`);
    if (params.increaseRate) args.push(`--increase-rate ${params.increaseRate}`);
    if (params.decreaseRate) args.push(`--decrease-rate ${params.decreaseRate}`);
    
    return args.join(' ');
  };

  useEffect(() => {
    fetchStatus();
    const interval = setInterval(fetchStatus, 5000);
    return () => clearInterval(interval);
  }, [fetchStatus]);

  return {
    status,
    statistics,
    parameters,
    setParameters,
    start,
    stop,
    fetchStatus
  };
}
