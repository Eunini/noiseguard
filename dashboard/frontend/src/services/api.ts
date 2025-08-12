import axios from 'axios';
import { AudioSample, NoiseEvent, ChartDataPoint, SystemStatus, Statistics, HourlyBreakdown, Config } from '../types';

const API_BASE = process.env.REACT_APP_API_URL || 'http://localhost:3001/api';

export class ApiService {
  private static instance: ApiService;

  public static getInstance(): ApiService {
    if (!ApiService.instance) {
      ApiService.instance = new ApiService();
    }
    return ApiService.instance;
  }

  async getStatus(): Promise<SystemStatus> {
    const response = await axios.get(`${API_BASE}/status`);
    return response.data;
  }

  async getSamples(limit: number = 100, hours: number = 24): Promise<{samples: AudioSample[], count: number, hours: number}> {
    const response = await axios.get(`${API_BASE}/samples`, {
      params: { limit, hours }
    });
    return response.data;
  }

  async getEvents(limit: number = 50, hours: number = 24): Promise<{events: NoiseEvent[], count: number, hours: number}> {
    const response = await axios.get(`${API_BASE}/events`, {
      params: { limit, hours }
    });
    return response.data;
  }

  async getChartData(hours: number = 24, interval: string = 'hour'): Promise<{data: ChartDataPoint[], interval: string, hours: number}> {
    const response = await axios.get(`${API_BASE}/chart-data`, {
      params: { hours, interval }
    });
    return response.data;
  }

  async getStatistics(hours: number = 24): Promise<Statistics> {
    const response = await axios.get(`${API_BASE}/statistics`, {
      params: { hours }
    });
    return response.data;
  }

  async getHourlyBreakdown(hours: number = 24): Promise<{breakdown: HourlyBreakdown[], hours: number}> {
    const response = await axios.get(`${API_BASE}/hourly-breakdown`, {
      params: { hours }
    });
    return response.data;
  }

  async getConfig(): Promise<Config> {
    const response = await axios.get(`${API_BASE}/config`);
    return response.data;
  }

  async updateConfig(config: Partial<Config>): Promise<{success: boolean, message: string}> {
    const response = await axios.post(`${API_BASE}/config`, config);
    return response.data;
  }

  async healthCheck(): Promise<{status: string, timestamp: string, uptime: number}> {
    const response = await axios.get(`${API_BASE.replace('/api', '')}/health`);
    return response.data;
  }
}

export default ApiService.getInstance();
