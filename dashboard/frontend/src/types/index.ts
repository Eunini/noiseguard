export interface AudioSample {
  timestamp: number;
  rms: number;
  db: number;
  peak: number;
}

export interface NoiseEvent {
  id: number;
  start_ts: number;
  end_ts: number;
  duration_ms: number;
  max_db: number;
  avg_db: number;
  notified: boolean;
}

export interface ChartDataPoint {
  time_group: string;
  avg_db: number;
  max_db: number;
  min_db: number;
  sample_count: number;
}

export interface SystemStatus {
  status: string;
  timestamp: string;
  last_24h: {
    total_samples: number;
    avg_db: number;
    max_db: number;
    min_db: number;
  };
}

export interface Statistics {
  samples: {
    total_samples: number;
    avg_db: number;
    max_db: number;
    min_db: number;
    anomalies: number;
  };
  events: {
    total_events: number;
    avg_duration: number;
    max_event_db: number;
    avg_event_db: number;
  };
  hours: number;
  timestamp: string;
}

export interface HourlyBreakdown {
  hour: string;
  avg_db: number;
  max_db: number;
  sample_count: number;
  event_count: number;
}

export interface Config {
  threshold_db?: number;
  sample_rate?: number;
  data_retention_days?: number;
  enable_email_alerts?: boolean;
  email_smtp_server?: string;
  email_to?: string;
  [key: string]: any;
}

export interface WebSocketMessage {
  type: 'sample_update' | 'config_update' | 'event' | 'status';
  data: any;
}
