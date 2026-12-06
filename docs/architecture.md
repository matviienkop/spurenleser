# Architecture

Spurtrak has one account system and separate credentials for users and devices. A user can own multiple trackers. Each tracker has one owner.

```mermaid
flowchart LR
    A[Android app] -->|User session over HTTPS| B[Java / Spring Boot API]
    A -->|Authenticated Bluetooth| T[ESP32 tracker]
    T -->|Device token over cellular HTTPS| B
    B --> M[(MongoDB replica set)]
    T --> J[(Local event journal)]
```

## Device exchange

The tracker records GNSS positions and non-command SMS locally. Event identities combine device, boot and sequence. The API acknowledges accepted identities; the firmware advances its durable cursor only after acknowledgement. Replays use the same identities.

Owners enqueue device commands through the API. The tracker polls, executes an allowed command and persists its result before acknowledging it. An interrupted execution reports an uncertain outcome rather than repeating an operation blindly. Settings snapshots contain secret-presence flags, not PINs or APN passwords.

## Ownership and deletion

User sessions authorize access to owned devices. Device tokens authorize only that device's exchange. Bluetooth onboarding uses a server challenge and a device proof; a radio connection alone does not grant ownership.

Deletion revokes the device before purging its events, SMS, challenges, queued commands and metadata. Ingestion transactions write the device document so an in-flight upload cannot recreate data after revocation. A deleted device needs fresh provisioning to be added again.

## Component boundaries

The Android app and tracker each have their own backend address. Changing one does not automatically redirect the other. The Android cache is scoped by server, account and device. An app refresh preserves unsaved edits; a pending write is distinct from a confirmed device state.

The API is documented in [backend/README.md](https://github.com/matviienkop/spurtrak-backend#readme). Bluetooth authentication and onboarding are documented in [the firmware protocol](https://github.com/matviienkop/spurtrak-firmware/blob/main/docs/ble-protocol.md).
