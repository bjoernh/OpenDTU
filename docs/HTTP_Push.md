# HTTP Push Feature

## Overview

The HTTP Push feature allows OpenDTU to automatically push inverter measurement data to an external HTTP API endpoint at configurable intervals. This enables integration with custom monitoring systems, databases, or third-party services without requiring them to poll the OpenDTU device.

## Features

- Push inverter data to any HTTP/HTTPS endpoint
- Configurable push interval (5-3600 seconds)
- Authentication via customizable HTTP headers (Bearer tokens, API keys, etc.)
- Automatic retry with exponential backoff on failures
- Comprehensive logging for troubleshooting
- JSON payload with detailed inverter measurements

## Configuration

### Via Web Interface

1. Navigate to Settings > HTTP Push (when web interface is implemented)
2. Configure the following parameters:
   - **Enabled**: Toggle to enable/disable the feature
   - **API URL**: The endpoint URL (must start with http:// or https://)
   - **Auth Token**: Optional authentication token
   - **Auth Header Name**: Header name for authentication (default: "Authorization")
   - **Publish Interval**: How often to push data in seconds (5-3600)
   - **Retry Attempts**: Number of retry attempts on failure (0-10)
   - **Request Timeout**: HTTP request timeout in milliseconds (1000-60000)

### Via Web API

#### Get Current Configuration

```bash
GET /api/httppush/config
```

Requires admin authentication.

**Response:**
```json
{
  "httppush_enabled": true,
  "httppush_url": "https://api.example.com/solar/data",
  "httppush_auth_token": "your-token-here",
  "httppush_auth_header": "Authorization",
  "httppush_publish_interval": 30,
  "httppush_retry_attempts": 3,
  "httppush_request_timeout": 10000
}
```

#### Update Configuration

```bash
POST /api/httppush/config
Content-Type: application/json

{
  "httppush_enabled": true,
  "httppush_url": "https://api.example.com/solar/data",
  "httppush_auth_token": "your-token-here",
  "httppush_auth_header": "Authorization",
  "httppush_publish_interval": 30,
  "httppush_retry_attempts": 3,
  "httppush_request_timeout": 10000
}
```

Requires admin authentication.

### Via Configuration File

Edit `config.json` and add the `httppush` section:

```json
{
  "httppush": {
    "enabled": true,
    "url": "https://api.example.com/solar/data",
    "auth_token": "your-token-here",
    "auth_header_name": "Authorization",
    "publish_interval": 30,
    "retry_attempts": 3,
    "request_timeout": 10000
  }
}
```

## JSON Payload Format

The HTTP Push feature sends a JSON payload with the following structure:

```json
{
  "timestamp": "2025-10-19T14:30:00+02:00",
  "dtu_serial": "99978563412",
  "inverters": [
    {
      "serial": "114172220361",
      "name": "Hoymiles-HM-1500",
      "reachable": true,
      "producing": true,
      "last_update": 1729341000,
      "measurements": {
        "power_ac": 1234.5,
        "voltage_ac": 230.2,
        "current_ac": 5.36,
        "frequency": 50.01,
        "power_factor": 0.99,
        "temperature": 45.2,
        "efficiency": 96.8,
        "yield_day": 12.5,
        "yield_total": 2456.8,
        "power_dc": 1275.3
      },
      "dc_channels": [
        {
          "channel": 1,
          "name": "South Roof",
          "power": 637.1,
          "voltage": 38.5,
          "current": 16.5,
          "yield_day": 6.2,
          "yield_total": 1228.4,
          "irradiation": 85.2
        },
        {
          "channel": 2,
          "name": "West Roof",
          "power": 638.2,
          "voltage": 38.7,
          "current": 16.5,
          "yield_day": 6.3,
          "yield_total": 1228.4,
          "irradiation": 85.5
        }
      ]
    }
  ]
}
```

### Field Descriptions

#### Root Level
- `timestamp`: ISO 8601 formatted timestamp with timezone
- `dtu_serial`: Serial number of the DTU (hex format)
- `inverters`: Array of inverter objects

#### Inverter Object
- `serial`: Inverter serial number (hex string)
- `name`: User-configured inverter name
- `reachable`: Boolean indicating if inverter is reachable
- `producing`: Boolean indicating if inverter is producing power
- `last_update`: Unix timestamp of last data update

#### Measurements Object (AC Output)
- `power_ac`: AC power output in watts
- `voltage_ac`: AC voltage in volts
- `current_ac`: AC current in amperes
- `frequency`: Grid frequency in Hz
- `power_factor`: Power factor (0-1)
- `temperature`: Inverter temperature in °C
- `efficiency`: Conversion efficiency in %
- `yield_day`: Energy produced today in kWh
- `yield_total`: Total energy produced in kWh
- `power_dc`: Total DC input power in watts

#### DC Channel Object
- `channel`: Channel number (1-based)
- `name`: User-configured channel name (if set)
- `power`: DC power in watts
- `voltage`: DC voltage in volts
- `current`: DC current in amperes
- `yield_day`: Energy produced today in kWh
- `yield_total`: Total energy produced in kWh
- `irradiation`: Panel irradiation in %

Note: Not all fields may be present for all inverter models. The payload only includes fields that have valid data.

## Authentication

The HTTP Push feature supports flexible authentication through custom headers:

### Bearer Token (Default)
If you set the auth header to "Authorization" and provide a token, the feature automatically prepends "Bearer " if not already present:

```
Authorization: Bearer your-token-here
```

### Custom Headers
You can use any header name for authentication:

```
X-API-Key: your-api-key
Token: your-token
```

### No Authentication
Leave the `auth_token` field empty to send requests without authentication.

## Error Handling and Retry Logic

The HTTP Push feature includes robust error handling:

1. **Network Check**: Skips push if network is not connected
2. **Radio Check**: Postpones push if inverter radios are busy
3. **Exponential Backoff**: On failure, waits progressively longer (5s, 10s, 20s, ...)
4. **Retry Attempts**: Configurable number of retry attempts
5. **Logging**: Detailed logs for troubleshooting (see below)

## Logging

The HTTP Push feature logs to the "httppush" module. To see logs:

1. Configure logging level via Settings > Logging
2. Set "httppush" module to desired level (DEBUG for detailed logs)
3. View logs via serial console or web console

### Log Examples

```
[INFO] [httppush] HTTP Push Handler initialized. URL: https://api.example.com, Interval: 30 seconds
[INFO] [httppush] Preparing to push data to https://api.example.com
[DEBUG] [httppush] Built payload with 2 inverters, size: 1234 bytes
[INFO] [httppush] Sending HTTP POST to https://api.example.com
[INFO] [httppush] HTTP Response code: 200
[INFO] [httppush] Successfully pushed data to API
```

### Error Logs

```
[ERROR] [httppush] Client error 401: Unauthorized
[ERROR] [httppush] Failed to push data to API (attempt 1/3)
[INFO] [httppush] Will retry in 5 seconds
```

## Performance Considerations

- **Non-Blocking**: HTTP requests run asynchronously and don't block inverter polling
- **Memory**: JSON payload size varies with inverter count and channel count
- **Network**: Each push generates HTTP traffic (~1-5 KB depending on inverter count)
- **Interval**: Minimum 5 seconds to prevent overloading the ESP32

## Security Considerations

- **HTTPS**: Use HTTPS endpoints when possible for encrypted communication
- **Token Storage**: Auth tokens are stored in plaintext in config.json
- **Access Control**: Configure your API endpoint with proper authentication
- **Network**: Ensure your OpenDTU is on a trusted network

## Troubleshooting

### Data Not Being Pushed

1. Check if HTTP Push is enabled in configuration
2. Verify URL is correct and starts with http:// or https://
3. Check network connectivity
4. Review logs for error messages
5. Verify API endpoint is reachable from OpenDTU's network

### Authentication Failures

1. Verify auth token is correct
2. Check auth header name matches your API's requirements
3. Test API endpoint with curl/Postman using same credentials

### Timeout Errors

1. Increase request timeout value
2. Check if API endpoint is slow to respond
3. Verify network latency is acceptable

### Empty Payloads

1. Ensure inverters have recent data
2. Check inverter connectivity
3. Verify inverters are producing (check time of day)

## Example API Endpoint Implementation

Here's a simple example of an API endpoint that receives OpenDTU data:

### Python (Flask)
```python
from flask import Flask, request, jsonify

app = Flask(__name__)

@app.route('/solar/data', methods=['POST'])
def receive_data():
    # Verify authentication
    auth_header = request.headers.get('Authorization')
    if not auth_header or not auth_header.startswith('Bearer '):
        return jsonify({'error': 'Unauthorized'}), 401

    token = auth_header.split(' ')[1]
    if token != 'your-secret-token':
        return jsonify({'error': 'Invalid token'}), 401

    # Process data
    data = request.json
    print(f"Received data for {len(data['inverters'])} inverters")

    # Store in database, forward to other services, etc.
    # ...

    return jsonify({'status': 'success'}), 200

if __name__ == '__main__':
    app.run(host='0.0.0.0', port=5000)
```

### Node.js (Express)
```javascript
const express = require('express');
const app = express();

app.use(express.json());

app.post('/solar/data', (req, res) => {
    // Verify authentication
    const authHeader = req.headers.authorization;
    if (!authHeader || !authHeader.startsWith('Bearer ')) {
        return res.status(401).json({ error: 'Unauthorized' });
    }

    const token = authHeader.split(' ')[1];
    if (token !== 'your-secret-token') {
        return res.status(401).json({ error: 'Invalid token' });
    }

    // Process data
    const data = req.body;
    console.log(`Received data for ${data.inverters.length} inverters`);

    // Store in database, forward to other services, etc.
    // ...

    res.json({ status: 'success' });
});

app.listen(5000, () => {
    console.log('Server running on port 5000');
});
```

## Integration Examples

### Home Assistant

You can integrate OpenDTU HTTP Push with Home Assistant using a RESTful sensor or automation.

### InfluxDB

Push data directly to InfluxDB using the InfluxDB HTTP API:

```
URL: https://your-influxdb:8086/api/v2/write?org=your-org&bucket=solar
Auth Header: Authorization
Auth Token: Token your-influxdb-token
```

Then create a middleware service to transform the JSON payload to InfluxDB line protocol.

### Custom Dashboard

Build a custom dashboard by pushing data to your own API that stores it in a database (PostgreSQL, MySQL, MongoDB, etc.) and serves it to a web frontend.

## Compatibility

- OpenDTU firmware version: 0.1.31+
- Requires ESP32 with network connectivity
- Works with all supported Hoymiles inverter models

## Future Enhancements

Potential future features:
- Multiple endpoint support
- Data filtering/transformation options
- WebSocket support for real-time pushing
- Local buffering to disk for reliability
- OAuth 2.0 authentication
- Prometheus push gateway support

## Support

For issues, questions, or feature requests, please visit:
https://github.com/tbnobody/OpenDTU

## License

This feature is part of OpenDTU and is licensed under GPL-2.0-or-later.
