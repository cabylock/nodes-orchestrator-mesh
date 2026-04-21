import { Body, Controller, Get, Post, Query } from '@nestjs/common';
import { SensorService } from './sensor.service';
import { CreateSensorInput, QuerySensorInput } from '../../input/sensor.input';
import { SensorOutput } from '../../output/sensor.output';

@Controller('sensors')
export class SensorController {
  constructor(private readonly sensorService: SensorService) { }

  /**
   * POST /api/sensors
   * Write a temperature / humidity reading.
   *
   * Body: CreateSensorInput
   */
  @Post()
  async write(@Body() input: CreateSensorInput): Promise<{ message: string }> {
    await this.sensorService.write(input);
    return { message: 'Sensor reading written successfully' };
  }

  /**
   * GET /api/sensors
   * Query temperature / humidity readings.
   *
   * Query params: nodeId, start, end, limit
   */
  @Get()
  async query(@Query() input: QuerySensorInput): Promise<SensorOutput[]> {
    return this.sensorService.query(input);
  }
}
