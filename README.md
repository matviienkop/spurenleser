# Spurtrak

Spurtrak is a GPS tracking system with an Android app, an ESP32 tracker and a self-hosted backend. This repository contains the components that share the device protocol and API.

The hardware target is the LILYGO T-SIM7000G, PCB 20200415, with ESP32-WROVER-E and SIM7000G.

## Components

| Directory | Purpose | Version |
| --- | --- | --- |
| [android-app](android-app/) | Android maps, accounts, Bluetooth onboarding and remote settings | 0.9.1 |
| [tracker-firmware](tracker-firmware/) | GNSS, SMS, Bluetooth and cellular HTTPS exchange | 0.4.1 |
| [backend](backend/) | Java / Spring Boot API, device ownership, telemetry and command queue | Prototype |
| [board-diagnostics](board-diagnostics/) | Separate ESP-IDF project for hardware checks | See component README |
| [docs](docs/) | Architecture and hardware documentation | |

## How it works

The Android app signs into the backend and displays the user's trackers. Bluetooth onboarding installs settings and proves possession of a provisioned device. The tracker stores events locally, uploads them over cellular HTTPS and polls for commands. MongoDB stores ownership, history, received SMS and confirmed settings.

Application settings and tracker settings are separate. Device settings can be read and changed through Bluetooth or the backend command queue. Queued changes become confirmed only after the tracker replies.

See [architecture](docs/architecture.md), [hardware](docs/hardware.md) and each component's README for setup instructions.

## Development

Each component has its own build configuration. Android requires JDK 17 and Android SDK 35. The backend uses JDK 25, Maven and a MongoDB replica set. Firmware builds use ESP-IDF 6.1.1.

```sh
# From android-app/
./gradlew assembleDebug testDebugUnitTest lintDebug
./gradlew checkstyleSource
./gradlew pmdSource

# From backend/
mvn test
mvn checkstyle:check
mvn pmd:check

# From the repository root, after activating ESP-IDF
idf.py -C tracker-firmware build
bash tracker-firmware/tests/run.sh
```

Backend integration tests need a disposable MongoDB replica set. Follow `backend/README.md` and set `TRACKER_TEST_MONGO_URI`. Tests create and remove their own temporary database.

## Credentials and deployment

Keep Maps keys, OAuth client secrets, environment files, device tokens, NVS provisioning images and signing keys outside this repository. Component READMEs describe the private configuration paths and environment variables. Android builds without a Maps key can use OpenStreetMap.

The repository includes deployment templates, not a database or device backup. Local toolchains, build output, raw board logs, hardware photos and working notes are excluded.

## Prototype limits

- Cellular exchange temporarily pauses GNSS and SMS polling on the current modem setup.
- Commands arrive when the tracker connects, not as immediate push messages.
- Cold-boot HTTPS currently waits for a valid GNSS-derived clock.
- The flash journal is finite and replaces its oldest records when full.
- Multipart SMS appears as numbered parts.
- A single-member MongoDB replica set supports transactions but provides no host redundancy.
- OTA updates, flash encryption, secure boot and production-scale load testing remain future work.

## Repository and releases

Spurtrak belongs to the personal account [matviienkop](https://github.com/matviienkop). Changes spanning the API, firmware and app belong in one pull request. Component versions remain independent; release tags use names such as `android/v0.9.1` and `firmware/v0.4.1`.

No project-wide open-source license has been selected. Third-party files retain their license notices, including the bundled Leaflet assets.
