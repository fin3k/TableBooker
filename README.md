# TableBooker

TableBooker is a real-time table occupancy system. For now there is only foosball table controlled. A physical status
device communicates with Supabase, while a web application displays the latest
table status in a browser.

## System Overview

```text
ESP32 S2 Mini
    | built-in Wi-Fi
    | HTTPS POST
    v
Supabase Edge Function
    |
    v
Supabase PostgreSQL table
    |
    | Supabase Realtime
    v
Web application hosted on Cloudflare Workers
```

- The ESP32 device sends the table status and, when occupied, the remaining
  occupancy time to a Supabase Edge Function.
- The Edge Function validates the device token and updates the table.
- The web application reads the current status and subscribes to Supabase
  Realtime updates.
- The web application is built with Vite and deployed through Cloudflare
  Workers using the Cloudflare Vite plugin.

## Statuses

| Status | Meaning |
|---|---|
| `free` | The table is available |
| `occupied` | The table is in use |
| `lunch_break` | Lunch break - advised not to use a table |

Additional web status indicators:

- **Offline**: no device update has been received for more than three minutes.
- **Lunch break**: shown on weekdays from 12:00 to 13:00 Warsaw time.
- **Scheduled notice**: the web interface displays an operations notice outside
  the weekdays' 07:00-17:00 operating window.

## ESP32 Device

The firmware is designed for an **ESP32 S2 Mini** board. It uses the board's
**built-in Wi-Fi module** to connect to the network and publish updates.

### Arduino IDE Configuration

Use these settings in Arduino IDE:

| Setting | Value |
|---|---|
| Board | `ESP32S2 Dev Module` |
| USB CDC On Boot | `Enabled` |
| Upload Mode | `Internal USB` |
| Serial baud rate | `115200` |

After entering the board's BOOT and RESET sequence, select the COM port reported
by the ESP32 S2 Mini.

### Firmware Behavior

An occupied booking lasts 20 minutes. The remaining time is divided into four
LED quarters. During the final 60 seconds, the remaining LED blinks.

The device:

- retries Wi-Fi connection and reinitializes it after repeated failures;
- synchronizes Polish/Central European time through NTP;
- switches to lunch-break state between 12:00 and 13:00;
- returns to free state after lunch or when the occupied timer expires;
- sends state changes to Supabase;
- sends heartbeat updates every 60 seconds;
- retries failed server synchronization every 10 seconds;
- applies 50 ms button debounce.

### Connected Components

| Component | ESP32 pin |
|---|---:|
| Free button | 18 |
| Occupied button | 16 |
| Buzzer | 38 |
| Green LED | 7 |
| White LED | 33 |
| Red LEDs | 35, 37, 3, 5 |

Buttons use `INPUT_PULLUP`; a press is detected as a logic-low input.

### Firmware API Payload

The device sends a JSON `POST` request to the Supabase Edge Function:

```json
{
  "status": "occupied",
  "remaining_seconds": 1200
}
```

The request includes a `x-device-token` header. Valid statuses are `free`,
`occupied`, and `lunch_break`.

## Supabase

The Edge Function is located at
[`src/supabase/edge_function.ts`](/src/supabase/edge_function.ts).

It:

- allows `POST` and browser CORS preflight requests;
- validates `x-device-token`;
- accepts only supported statuses;
- limits `remaining_seconds` to 1-1200 seconds;
- updates `foosball_table_status` for the `foosball` table;
- updates `status`, `occupied_till`, `last_seen`, and `updated_at`;
- returns the resulting status and booking information.

The web application uses the Supabase table and channel:

- Table: `foosball_table_status`
- Table ID: `foosball`
- Realtime channel: `foosball-status`
- Realtime event: PostgreSQL `UPDATE`

## Web Application

The web application is located in [`src/web/`](/src/web/).

It is a Vite application that:

- loads the initial table state from Supabase;
- listens for Realtime updates;
- displays free, occupied, lunch-break, and offline states;
- shows the occupied release time or scheduled booking end time;
- refreshes status calculations every 15 seconds;
- reloads data when the browser tab becomes visible;

### Web Requirements

- Node.js LTS
- npm
- Cloudflare account for deployment

### Install

```powershell
cd src\web
npm ci
```

### Development

```powershell
npm run dev
```

Vite normally serves the application at `http://localhost:5173/`.

### Build

```powershell
npm run build
```

The production output is written to `src/web/dist/`.

### Deploy

```powershell
npm run deploy
```

This runs the production build and deploys the result with Wrangler. The
Cloudflare worker name is `table-status`.

## Configuration

Sensitive values must remain outside source control. The repository is configured
to ignore local environment and firmware secret files.

### ESP32 Firmware

Create [`src/TableBooker/secrets.h`](/src/TableBooker/secrets.h) locally with:

```cpp
#ifndef SECRETS_H
#define SECRETS_H

inline const char* WIFI_SSID = "your-wifi-name";
inline const char* WIFI_PASSWORD = "your-wifi-password";

inline const char* const API_URL =
    "https://your-project.supabase.co/functions/v1/update-table-status";
inline const char* const DEVICE_API_TOKEN = "your-device-token";

#endif
```

The firmware also uses a stored root CA certificate in
[`src/TableBooker/RootCa.h`](/src/TableBooker/RootCa.h) for the secure HTTPS
connection.

### Web Application

Create `src/web/.env.local` with:

```dotenv
VITE_SUPABASE_URL=https://your-project.supabase.co
VITE_SUPABASE_PUBLISHABLE_KEY=your-publishable-key
```

### Supabase Edge Function

Configure these environment variables in Supabase:

| Variable | Purpose |
|---|---|
| `DEVICE_API_TOKEN` | Authenticates ESP32 requests |
| `SUPABASE_URL` | Supabase project URL |
| `SUPABASE_SECRET_KEYS` | JSON secret-key configuration, with a `default` key |
| `SUPABASE_SERVICE_ROLE_KEY` | Optional fallback secret key |

Do not publish Wi-Fi passwords, API tokens, service-role keys, or Supabase secret
keys in documentation or commits.

## Repository Structure

```text
TableBooker/
├── README.md
├── LICENSE
├── doc/
│   └── ...
└── src/
    ├── TableBooker/
    │   ├── TableBooker.ino
    │   ├── SupabaseApi.cpp
    │   ├── SupabaseApi.h
    │   ├── RootCa.h
    │   └── secrets.h
    ├── supabase/
    │   └── edge_function.ts
    └── web/
        ├── src/
        ├── index.html
        ├── package.json
        ├── vite.config.js
        └── wrangler.jsonc
```

## License

This project is licensed under the MIT License. See [LICENSE](/LICENSE).
