# LiveOSC [![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

No-code OSC IN/OUT for Unreal Engine. Bind any Details-panel property to an
OSC address with customizable addresses, range mapping, interval-based or
on-change transmission, and multi-message bundling — without writing a line
of Blueprint or C++.

An open-source tool for theatre designers who need to send and receive OSC
messages to/from lighting consoles, audio systems, and other show-control
devices.

> **See also:** [SpatialFabric](../SpatialFabric/) — a multi-protocol spatial
> audio overlay built on top of LiveOSC, supporting ADM-OSC, d&b DS100,
> RTTrPM, QLab, and more.

---

## Requirements

| Requirement | Version |
|-------------|---------|
| Unreal Engine | 5.4 or newer (developed on 5.7) |
| Visual Studio | 2022 (Windows) |
| UE Plugin | **OSC** (built-in, must be enabled in your project) |

---

## Quick Start

1. **Copy the plugin** into your project's `Plugins/` folder.

2. **Enable the plugin** in the editor:
   Edit → Plugins → search "LiveOSC" → enable → restart.

3. **Open the LiveOSC panel**:
   Window → LiveOSC  (or use the toolbar button if registered).

4. **Configure connection**:
   - *Listen* — IP and port the OSC server will receive on (default `0.0.0.0:8000`).
   - *Send* — IP and port to transmit to (default `127.0.0.1:9000`).
   - Click **Start Listening** and **Connect**.

5. **Add bindings**:
   - Right-click any float property in the Details panel → **Expose to LiveOSC**
     to add it as an incoming (RX) or outgoing (TX) binding.
   - Or click **+ Add blank** in the panel and fill in the fields manually.

6. **Check the OSC Address Index** at the bottom of the panel for a live
   reference of every active address, direction, and range mapping.

---

## Building from Source

```batch
"C:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" ^
    YourProjectEditor Win64 Development ^
    "C:\path\to\YourProject.uproject" -WaitMutex
```

Adjust the UE path and target name to match your installation.

---

## Feature Overview

### Receive (OSC → Actor)

Incoming OSC messages are matched by address to a **Receive Binding** and the
float value is applied to the target actor's property.  An optional range map
remaps the incoming value before application.

Supported property types:
- Light: Intensity, Color (R/G/B), Temperature
- Transform: Location (X/Y/Z), Rotation (Pitch/Yaw/Roll), Scale (X/Y/Z)
- Audio: Volume, Pitch
- Post Process: Bloom Intensity, Exposure Compensation, Vignette, Motion Blur
- Material Parameter Collection: Scalar, Vector (R/G/B/A)
- Generic: any float-compatible property via dot-separated path

### Transmit (Actor → OSC)

Outgoing bindings read actor properties and send them as OSC messages.
Each binding can be configured with:

| Option | Description |
|--------|-------------|
| **Interval** | Minimum seconds between sends (0 = every frame) |
| **On Change Only** | Only send when the value has changed |
| **Bundle Group** | Name to group bindings into one OSC bundle or multi-arg message |
| **Range Map** | Remap the property value before sending |

### Range Mapping

Each binding (RX and TX) has an optional `FLiveOSCRangeMap`:

```
Input value → [InMin, InMax]  →  linear remap  →  [OutMin, OutMax]  →  optional clamp
```

When disabled, the raw value is passed through unchanged.

### Bundling

Transmit bindings with the same **Bundle Group** name are sent together:

- **Multi-Message Bundle** — one OSC bundle packet containing one message per binding.
- **Multi-Arg** — one OSC message with the address from `FLiveOSCTransmitBundleConfig.CustomAddress`
  and all values as separate float arguments.

### Generic Property Paths

Set `TargetProperty = GenericProperty` and provide a dot-separated `PropertyPath`
such as `RootComponent.RelativeLocation.X`.  The resolver walks component
chains and struct fields using UE's reflection system.

Right-clicking a Details panel property and choosing
**Expose to LiveOSC** automatically builds this path for you, including
auto-splitting struct types (FVector, FRotator, FLinearColor) into their
float sub-components.

---

## Editor Panel

The **LiveOSC** panel (Window → LiveOSC) is divided into sections:

| Section | Purpose |
|---------|---------|
| **Header** | Live server / client connection status |
| **Connection** | Listen IP/port, send IP/port, connect/disconnect buttons |
| **Exposed Properties** | Properties marked via the Details panel context menu |
| **Incoming Bindings** | Receive (OSC → Actor) binding list |
| **Outgoing Bindings** | Transmit (Actor → OSC) binding list |
| **OSC Address Index** | Static reference table: every active address, direction (IN/OUT), type, and range info |

Changes to bindings are saved with the level (`MarkPackageDirty`).

---

## Architecture

### Module Layout

```
Plugins/LiveOSC/
├── LiveOSC.uplugin
├── README.md
├── Docs/
│   └── LightTypeSupport.md
└── Source/
    ├── LiveOSC/                 # Runtime module (game + editor)
    │   ├── LiveOSC.Build.cs
    │   └── Public/
    │       ├── LiveOSCActorUtils.h        — LiveOSC_GetActorLabel() helper
    │       ├── LiveOSCBlueprintLibrary.h  — GetLiveOSCManager() Blueprint node
    │       ├── LiveOSCClientComponent.h   — Sends OSC UDP packets
    │       ├── LiveOSCDispatcher.h        — Routes RX messages to actor properties
    │       ├── LiveOSCManagerActor.h      — Central coordinator actor
    │       ├── LiveOSCPropertyResolver.h  — Dot-path float property read/write
    │       ├── LiveOSCServerComponent.h   — Receives OSC UDP packets
    │       ├── LiveOSCTransmitter.h       — Reads actor properties, sends TX
    │       └── LiveOSCTypes.h             — All shared data types and structs
    └── LiveOSCEditor/           # Editor-only module
        ├── LiveOSCEditor.Build.cs
        └── Public/
            ├── LiveOSCEditorModule.h      — Tab, row extension, editor tickable
            ├── PropertyExposeSubsystem.h  — Tracks which properties are exposed
            └── UI/
                ├── LiveOSCPanelWidget.h        — UMG widget version of the panel
                ├── LiveOSCPropertyPickerTypes.h — FLiveOSCPropertyCandidate
                └── SPropertyPickerPopup.h      — Actor/property picker popup
```

### Runtime Components

| Class | Role |
|-------|------|
| `ALiveOSCManagerActor` | Owns all components; holds all binding arrays; entry point for Blueprint |
| `ULiveOSCServerComponent` | Wraps `UOSCServer`; fires `OnMessageReceived` for each incoming float message |
| `ULiveOSCClientComponent` | Wraps `UOSCClient`; exposes typed send helpers (float, color, string, bundle) |
| `ULiveOSCDispatcher` | O(1) address-index lookup → apply value to actor (light/transform/audio/MPC/PP/generic) |
| `ULiveOSCTransmitter` | Per-binding interval timer → read property → range-map → send via Client |
| `LiveOSCPropertyResolver` | Walks UE reflection to get/set any float-compatible property by dot path |
| `FLiveOSCTypes` | `FLiveOSCRangeMap`, `FLiveOSCReceiveBinding`, `FLiveOSCTransmitBinding`, config structs |

### Data Flow

**Receive (OSC → Actor)**

```
UDP packet
  → UOSCServer
  → ULiveOSCServerComponent::HandleOSCMessage   (extract first float arg)
  → OnMessageReceived delegate
  → ALiveOSCManagerActor::OnOSCMessageReceived
  → ULiveOSCDispatcher::Dispatch
      → AddressIndex lookup (O(1))
      → FLiveOSCRangeMap::Apply
      → ApplyToActor  (light / transform / audio / MPC / post-process / generic)
```

**Transmit (Actor → OSC)**

```
Editor (no PIE):   FLiveOSCEditorTransmitTickable::Tick
PIE / Game:        ULiveOSCTransmitter::TickComponent
  → ALiveOSCManagerActor::ProcessOutgoingTransmit
  → ULiveOSCTransmitter::ProcessFrame
      → per binding: interval check → ReadPropertyValue → FLiveOSCRangeMap::Apply
      → ULiveOSCClientComponent::SendFloat / SendBundle / SendMultiArg
      → UOSCClient::SendOSCMessage / SendOSCBundle
```

**Actor resolution (Transmitter & Dispatcher)**

1. `TargetActor.Get()` if the soft pointer resolves in the current `GetWorld()`.
2. Otherwise search all actors in the current world by `CachedActorLabel`.
3. Returns `nullptr` (and skips transmission) if neither resolves — prevents
   reading from the wrong world (editor vs PIE).

### UE Version Compatibility

| Feature | Min Version |
|---------|-------------|
| Plugin API | UE 5.4 |
| `TObjectPtr` | UE 5.0 |
| `EAllowShrinking` | UE 5.5 (guarded with `#if ENGINE_MINOR_VERSION >= 5`) |

### Module Dependencies

```
LiveOSC (runtime):
    Core, CoreUObject, Engine, UMG, OSC, PropertyPath, Slate, SlateCore, InputCore

LiveOSCEditor (editor-only):
    LiveOSC, EditorSubsystem, PropertyEditor, UnrealEd, Blutility,
    LevelEditor, EditorFramework, OSC, WorkspaceMenuStructure, ToolMenus
```

---

## Blueprint API

| Node | Description |
|------|-------------|
| `GetLiveOSCManager` | Find or spawn the ALiveOSCManagerActor in the current world |
| `StartServer` / `StopServer` | Start/stop the OSC receive server |
| `ConnectClient` / `DisconnectClient` | Open/close the OSC send socket |
| `IsServerActive` / `IsClientActive` | Query connection state |
| `RebuildAddressCache` | Refresh address index after runtime binding changes |
| `SendTestMessage` | Send a single float to an arbitrary OSC address |
| `GetRecentLog` | Retrieve recent log entries |
| `GetOutgoingPreviewData` | Snapshot of current transmit values for all bindings |

---

## License

MIT License — see [LICENSE](LICENSE) for full text.

Copyright (c) 2026 SpatialFabric Contributors.

---

## Related Plugins

- [SpatialFabric](../SpatialFabric/) — Multi-protocol spatial audio overlay
  that reuses LiveOSC's `ULiveOSCServerComponent` and
  `ULiveOSCClientComponent` for all network I/O. Adds Stage Volume
  normalization, coordinate transforms, and protocol adapters for ADM-OSC,
  d&b DS100, RTTrPM, QLab, SpaceMap Go, and TiMax.
