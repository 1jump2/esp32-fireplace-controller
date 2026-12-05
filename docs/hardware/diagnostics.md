# Local diagnostics

Open the USB serial monitor at the configured baud rate (currently 115200). A JSON snapshot is printed after radio initialisation. Send a question mark (?) to request another snapshot. This operation never transmits RF.

The snapshot includes active profile, configured frequency, radio readiness, uptime, free heap, supported command names, command execution counters, last command result and most recent driver error. Counters are session-local and reset on reboot. Success means transmission only, not appliance acknowledgement. Radio readiness reflects initialisation, not a continuous hardware health check. Unknown command strings rejected by network parsing are not counted.

No credentials or raw RF captures are included. Network exposure is deferred until authentication is implemented. RF reception, RSSI and capture tooling remain future work.
