/**
 * Internal domain object.
 * Represents a single sensor reading after it has been mapped from a raw
 * InfluxDB result row. Used inside the service layer.
 */
export class SensorDto {
  nodeId: string;
  temperature: number | null;
  humidity: number | null;
  /** Parsed timestamp from InfluxDB */
  timestamp: Date;

  /** Map a raw InfluxDB result row to a domain DTO */
  static fromInfluxRow(row: Record<string, unknown>): SensorDto {
    const dto = new SensorDto();
    dto.nodeId = row['node_id'] as string;
    dto.temperature = (row['temperature'] as number) ?? null;
    dto.humidity = (row['humidity'] as number) ?? null;
    dto.timestamp = new Date(row['time'] as string);
    return dto;
  }
}
