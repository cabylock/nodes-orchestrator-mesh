import { Injectable, Logger } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import { Point } from '@influxdata/influxdb3-client';
import { InfluxdbService } from '../../database/influxdb/influxdb.service';
import { CreateSensorInput, QuerySensorInput } from '../../input/sensor.input';
import { SensorDto } from '../../dto/sensor.dto';
import { SensorOutput } from '../../output/sensor.output';

const MEASUREMENT = 'sensors';

@Injectable()
export class SensorService {
  private readonly logger = new Logger(SensorService.name);
  private readonly database: string;

  constructor(
    private readonly influxdbService: InfluxdbService,
    private readonly configService: ConfigService,
  ) {
    this.database = this.configService.get<string>('INFLUXDB_DATABASE') || '';
  }

  // -------------------------------------------------------------------------
  // Write flow: input -> dto -> write to db
  // -------------------------------------------------------------------------

  async write(input: CreateSensorInput): Promise<void> {
    const point = new Point(MEASUREMENT).tag('node_id', input.nodeId);

    if (input.temperature !== undefined) point.floatField('temperature', input.temperature);
    if (input.humidity !== undefined) point.floatField('humidity', input.humidity);
    if (input.timestamp) point.timestamp(new Date(input.timestamp));

    this.logger.debug(`Writing point for node "${input.nodeId}"`);
    await this.influxdbService.getClient().write(point, this.database);
  }

  // -------------------------------------------------------------------------
  // Read flow: input -> read from db -> dto -> output
  // -------------------------------------------------------------------------

  async query(input: QuerySensorInput): Promise<SensorOutput[]> {
    const limit = Math.min(Number(input.limit) || 100, 1000);

    const conditions: string[] = [];
    if (input.nodeId) conditions.push(`node_id = '${input.nodeId}'`);
    if (input.start) conditions.push(`time >= '${input.start}'`);
    if (input.end) conditions.push(`time <= '${input.end}'`);

    const whereClause = conditions.length ? `WHERE ${conditions.join(' AND ')}` : '';
    const sql = `
      SELECT time, node_id, temperature, humidity
      FROM ${MEASUREMENT}
      ${whereClause}
      ORDER BY time DESC
      LIMIT ${limit}
    `;

    this.logger.debug(`Executing SQL: ${sql.trim()}`);

    // Step 1 – read raw rows from InfluxDB, map each to domain DTO
    const dtos: SensorDto[] = [];
    const result = this.influxdbService.getClient().queryPoints(sql, this.database);
    for await (const row of result) {
      dtos.push(SensorDto.fromInfluxRow(row as Record<string, unknown>));
    }

    // Step 2 – map domain DTOs to HTTP output objects
    return dtos.map(SensorOutput.fromDto);
  }
}
