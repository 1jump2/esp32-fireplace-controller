# State semantics

The legacy HTTP /state field and MQTT state topic now report observed power, initially UNKNOWN. No receiver or acknowledgement is implemented, so successful transmission does not change observed power. HTTP /state additionally exposes requested, transmitted and heating values. Requested and transmitted power are session-local and start UNKNOWN after reboot. Legacy command URLs remain temporarily available; authentication and network interface migration are outstanding. Do not deploy this development branch for unattended operation.
