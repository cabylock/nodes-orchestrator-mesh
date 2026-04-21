import {
  IsISO8601,
  IsNotEmpty,
  IsNumber,
  IsOptional,
  IsString,
  Matches,
  Max,
  Min,
} from 'class-validator';
import { IsInt } from 'class-validator';
import { Type } from 'class-transformer';

/** Validated HTTP request body for writing a sensor reading */
export class CreateSensorInput {
  /**
   * Node / device identifier (used as an InfluxDB tag).
   * Restricted to safe characters to prevent SQL / line-protocol injection.
   */
  @IsString()
  @IsNotEmpty()
  @Matches(/^[a-zA-Z0-9_-]+$/, {
    message: 'nodeId must only contain letters, numbers, hyphens and underscores',
  })
  nodeId: string;

  /** Temperature in °C */
  @IsOptional()
  @IsNumber()
  @Min(-100)
  @Max(150)
  temperature?: number;

  /** Relative humidity in % */
  @IsOptional()
  @IsNumber()
  @Min(0)
  @Max(100)
  humidity?: number;

  /** Optional ISO-8601 timestamp. Defaults to server time when omitted. */
  @IsOptional()
  @IsISO8601({ strict: true }, { message: 'timestamp must be a valid ISO-8601 string' })
  timestamp?: string;
}

/** Validated HTTP query parameters for reading sensor data */
export class QuerySensorInput {
  /**
   * Filter by node / device ID.
   * Restricted to safe characters to prevent SQL injection in the
   * dynamically built WHERE clause.
   */
  @IsOptional()
  @IsString()
  @Matches(/^[a-zA-Z0-9_-]+$/, {
    message: 'nodeId must only contain letters, numbers, hyphens and underscores',
  })
  nodeId?: string;

  /** ISO-8601 start of the time range. Example: "2026-04-21T00:00:00Z" */
  @IsOptional()
  @IsISO8601({ strict: true }, { message: 'start must be a valid ISO-8601 string' })
  start?: string;

  /** ISO-8601 end of the time range. Defaults to now when omitted. */
  @IsOptional()
  @IsISO8601({ strict: true }, { message: 'end must be a valid ISO-8601 string' })
  end?: string;

  /** Maximum number of rows to return (1 – 1000). Defaults to 100. */
  @IsOptional()
  @Type(() => Number)
  @IsInt()
  @Min(1)
  @Max(1000)
  limit?: number;
}
