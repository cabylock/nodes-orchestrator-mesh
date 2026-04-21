import { SensorDto } from '../dto/sensor.dto';

/**
 * HTTP response shape for a single sensor reading.
 * Timestamps are serialised as ISO-8601 strings for clean JSON output.
 */
export class SensorOutput {
  nodeId: string;
  temperature: number | null;
  humidity: number | null;
  /** ISO-8601 timestamp string */
  timestamp: string;

  /** Map a domain DTO to the HTTP output shape */
  static fromDto(dto: SensorDto): SensorOutput {
    const output = new SensorOutput();
    output.nodeId = dto.nodeId;
    output.temperature = dto.temperature;
    output.humidity = dto.humidity;
    output.timestamp = dto.timestamp.toISOString();
    return output;
  }
}
