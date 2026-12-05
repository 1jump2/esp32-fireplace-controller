# Firmware engineering standards

## Scope
Maintain a standalone, local ESP32 fireplace controller. Refactor the foundation before adding EF111EN support. Preserve upstream licensing, attribution and existing verified protocol behaviour. Do not assume shared modulation implies model compatibility.

## Architecture
- Inspect existing code and reuse established functionality before adding modules.
- Centralise command validation, dispatch and results. Derive exposed capabilities from supported command definitions.
- Separate hardware configuration, RF transport, protocol/profile definitions, state and network adapters. Introduce abstractions only where justified.
- Keep device identity, network settings and credentials configurable. Never commit secrets or private captures containing identifiers.
- Keep integration adapters independent of the core; preserve existing interfaces or document and test migrations.

## Safety and reliability
- Never bypass appliance thermal protection, thermostat or fan cooldown, or control heating by interrupting mains power.
- Distinguish requested state, transmission outcome, observed state and heating activity. Unknown is a valid state. Never infer appliance acknowledgement from radio transmission success.
- Reject unsupported commands and placeholder payloads. Require authentication for network control; do not expose control endpoints to the internet.
- Do not enable unattended heating until appliance-specific behaviour and failure handling have been validated. No automatic retransmission of stale heating commands after reboot or reconnect.
- Preserve captured RF bytes and timing during refactoring; changes require separate evidence and supervised hardware tests.

## Development workflow
- Keep main aligned with upstream until changes are reviewed. Use focused branches and small reviewable commits.
- Establish baseline builds for both existing PlatformIO environments. Record failures before fixing them.
- Add automated tests for command validation, capability derivation, state transitions and error handling; compile both profiles in CI without real credentials.
- Document compatibility, assumptions, configuration, wiring and diagnostic procedures. Mark unverified capabilities explicitly.
- Review changes for regressions, security, memory use and failure recovery. Distinguish static review, compilation, automated tests and physical verification in reports.
