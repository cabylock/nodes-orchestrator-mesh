import { Injectable, Logger, OnModuleDestroy } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import { InfluxDBClient } from '@influxdata/influxdb3-client';

@Injectable()
export class InfluxdbService implements OnModuleDestroy {
  private readonly logger = new Logger(InfluxdbService.name);
  private client: InfluxDBClient;

  constructor(private configService: ConfigService) {
    const host = this.configService.get<string>('INFLUXDB_URL') || 'http://localhost:8181';
    const token = this.configService.get<string>('INFLUXDB_TOKEN') || '';
    const database = this.configService.get<string>('INFLUXDB_DATABASE') || '';

    this.logger.log(`Initializing InfluxDB client`);

    this.client = new InfluxDBClient({
      host,
      token,
      database,
    });
  }

  getClient(): InfluxDBClient {
    return this.client;
  }

  async onModuleDestroy() {
    this.logger.log('Closing InfluxDB client connection');
    await this.client.close();
  }
}

