# TableBooker Web

Web application for the TableBooker foosball table occupancy system.

## Requirements

- Node.js (LTS)
- npm (included with Node.js)
- Git

## Installation

1. Clone the TableBooker repository.
2. Open a terminal in `src/web`.
3. Install dependencies:

```bash
npm ci
```

On Windows PowerShell, use:

```powershell
npm.cmd ci
```

Dependencies are defined in `package.json` and locked in `package-lock.json`.

## Development

Start the local development server:

```bash
npm run dev
```

On Windows PowerShell:

```powershell
npm.cmd run dev
```

Vite will display the local URL, usually:

`http://localhost:5173/`

## Production build

Build the application:

```bash
npm run build
```

On Windows PowerShell:

```powershell
npm.cmd run build
```

The production files are generated in the `dist/` directory.

## Deployment

The application is designed to be deployed using Cloudflare Workers.

Deployment instructions will be added once the Cloudflare environment is configured.

## Project structure

```text
web/
├── src/
│   ├── main.js
│   └── style.css
├── index.html
├── package.json
├── package-lock.json
├── vite.config.js
├── wrangler.jsonc
└── README.md
```

## Git

The `node_modules/`, `dist/` and `.wrangler/` directories are excluded from version control.

Always commit `package.json` and `package-lock.json`.