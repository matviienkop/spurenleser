# Spurtrak

[Project board](https://github.com/users/matviienkop/projects/2)

Spurtrak is a GPS tracking system with an Android app, an ESP32 tracker and a self-hosted backend. This repository contains shared documentation and links to the component repositories.

The hardware target is the LILYGO T-SIM7000G, PCB 20200415, with ESP32-WROVER-E and SIM7000G.

## Repositories

All repositories belong to [matviienkop](https://github.com/matviienkop).

| Repository | Purpose |
| --- | --- |
| [spurtrak](https://github.com/matviienkop/spurtrak) | Project documentation, architecture and hardware |
| [spurtrak-android-client](https://github.com/matviienkop/spurtrak-android-client) | Android maps, accounts, Bluetooth onboarding and remote settings |
| [spurtrak-backend](https://github.com/matviienkop/spurtrak-backend) | Spring Boot API, device ownership, telemetry and command queue |
| [spurtrak-firmware](https://github.com/matviienkop/spurtrak-firmware) | ESP32 tracker firmware, GNSS, SMS, Bluetooth and cellular HTTPS |

Board diagnostics were used for initial hardware validation. Their sources remain in this repository's history; they are no longer a maintained component.

## How it works

The Android app signs into the backend and displays the user's trackers. Bluetooth onboarding installs settings and proves possession of a provisioned device. The tracker stores events locally, uploads them over cellular HTTPS and polls for commands. MongoDB stores ownership, history, received SMS and confirmed settings.

Application settings and tracker settings are separate. Device settings can be read and changed through Bluetooth or the backend command queue. Queued changes become confirmed only after the tracker replies.

See [architecture](docs/architecture.md), [hardware](docs/hardware.md) and each component's README for setup instructions.

## Development

Clone the components next to this repository:

```sh
git clone git@github.com:matviienkop/spurtrak.git
git clone git@github.com:matviienkop/spurtrak-android-client.git
git clone git@github.com:matviienkop/spurtrak-backend.git
git clone git@github.com:matviienkop/spurtrak-firmware.git
```

Each component has its own build configuration, CI workflow and setup instructions. Android requires JDK 17 and Android SDK 35. The backend uses JDK 25, Maven and a MongoDB replica set. Firmware builds use ESP-IDF 6.1.1.

Open implementation issues and pull requests in the relevant component repository. Use this repository for system-wide design and work spanning several components. Link related issues and pull requests, and document API and BLE compatibility when changing a shared contract.

## Credentials and deployment

Keep Maps keys, OAuth client secrets, environment files, device tokens, NVS provisioning images and signing keys outside this repository. Component READMEs describe the private configuration paths and environment variables. Android builds without a Maps key can use OpenStreetMap.

The backend repository includes deployment templates, not a database or device backup. Local toolchains, build output, raw board logs, hardware photos and working notes are excluded.

## Prototype limits

- Firmware updates automatically from a matching board-specific release on external power or battery charge above 70%.
- At battery charge 50–100%, firmware records every 30 seconds in confirmed motion and uploads every 2 minutes; while stationary it wakes every 5 minutes. Below 50% or with unknown battery power it uses only the 15-minute energy-saving cycle. External power enables motion tracking and keeps the stationary 2-minute cycle awake.
- USB power disables the board's battery measurement branch; charge is reported unknown. External power is inferred from this board-specific ADC behavior.
- Cellular exchange temporarily pauses GNSS and SMS polling on the current modem setup.
- Commands arrive when the tracker connects, not as immediate push messages.
- Cold-boot HTTPS currently waits for a valid GNSS-derived clock.
- The flash journal is finite and replaces its oldest records when full.
- Multipart SMS appears as numbered parts.
- A single-member MongoDB replica set supports transactions but provides no host redundancy.
- Flash encryption, secure boot and production-scale load testing remain future work.

## Repository and releases

Spurtrak belongs to the personal account [matviienkop](https://github.com/matviienkop). Changes spanning the API, firmware and app use linked pull requests in the component repositories. Each component has independent versions and releases; tags can use `v0.10.2` or `v0.8.0` in the corresponding repository.

No project-wide open-source license has been selected. Third-party files retain their license notices, including the bundled Leaflet assets.
