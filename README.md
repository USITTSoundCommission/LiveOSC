# LiveOSC

No-code OSC IN/OUT for theatre designers. Bind Details-panel properties to OSC with customizable addresses, bundling, range mapping, and on-change transmission.

## Build Instructions

### Requirements

- Unreal Engine 5.7 (or compatible)
- Visual Studio 2022 (Windows)
- Project must have the **OSC** plugin enabled

### Building from Source

1. **Open the project** in Unreal Editor (double-click `USITT_OSC_Demo.uproject` or your project's `.uproject` file).

2. **Enable the plugin** (if not already):
   - Edit → Plugins
   - Search for "LiveOSC"
   - Enable the checkbox
   - Restart the editor if prompted

3. **Build from command line** (optional):

   ```batch
   "C:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" USITT_OSC_DemoEditor Win64 Development "C:\path\to\YourProject.uproject" -WaitMutex
   ```

   Replace the UE path and project path with your installation. For the demo project:

   ```batch
   "C:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" USITT_OSC_DemoEditor Win64 Development "C:\dev\USITT_OSC_Demo\USITT_OSC_Demo.uproject" -WaitMutex
   ```

4. **Rebuild from inside the editor**: File → Refresh Visual Studio Project, then build from your IDE or use the editor’s Compile button.

---

## Current Status

| Aspect | Status |
|--------|--------|
| **Version** | 1.0 (Beta) |
| **UE Compatibility** | 5.7 |
| **OSC Library** | Unreal built-in OSC plugin |

### Implemented

- **Receive (RX)**: OSC messages → actor/component properties
- **Transmit (TX)**: Actor/component properties → OSC messages
- **Property types**: Light, Transform, Audio, Post Process, MPC, Generic (float/numeric)
- **Range mapping**: In/Out min/max with optional clamp (when mapping enabled)
- **Transmit options**: Interval-based or on-change only
- **Bundling**: Multi-message bundles and multi-arg (single address, multiple floats)
- **Editor panel**: Slate UI for connection, bindings, and output preview
- **Property picker**: Add bindings from Details panel context menu (“Expose to LiveOSC”)
- **Editor/PIE support**: Transmit driven in editor (no PIE) via `FTickableEditorObject`; in PIE, `TransmitterComponent` ticks

### Notes

- Message log removed from the UI (output preview retained)
- Actor resolution fixed for PIE (uses correct world; falls back to `CachedActorLabel`)
- Range map clamping applies only when mapping is enabled
- `RootComponent` supported in generic property paths

---

## Code Breakdown

### Module Layout

```
Plugins/LiveOSC/
├── LiveOSC.uplugin              # Plugin descriptor
├── README.md
└── Source/
    ├── LiveOSC/                 # Runtime module
    │   ├── LiveOSC.Build.cs
    │   ├── Public/
    │   │   ├── LiveOSCActorUtils.h
    │   │   ├── LiveOSCBlueprintLibrary.h
    │   │   ├── LiveOSCClientComponent.h
    │   │   ├── LiveOSCManagerActor.h
    │   │   ├── LiveOSCDispatcher.h
    │   │   ├── LiveOSCPropertyResolver.h
    │   │   ├── LiveOSCServerComponent.h
    │   │   ├── LiveOSCTransmitter.h
    │   │   └── LiveOSCTypes.h
    │   └── Private/
    │       └── (matching .cpp files)
    └── LiveOSCEditor/           # Editor-only module
        ├── LiveOSCEditor.Build.cs
        ├── Public/
        │   ├── LiveOSCEditorModule.h
        │   ├── PropertyExposeSubsystem.h
        │   └── UI/
        │       ├── LiveOSCPanelWidget.h
        │       ├── LiveOSCPropertyPickerTypes.h
        │       └── SPropertyPickerPopup.h
        └── Private/
            └── (matching .cpp files, plus UI/SLiveOSCPanel)
```

### Runtime Module (LiveOSC)

| File | Role |
|------|------|
| **LiveOSCManagerActor** | Central actor; owns Server, Client, Dispatcher, Transmitter. Holds Receive/Transmit bindings and config. |
| **LiveOSCServerComponent** | Receives OSC via Unreal OSC; forwards to Manager → Dispatcher |
| **LiveOSCClientComponent** | Sends OSC via Unreal OSC (`UOSCClient`, `UOSCManager`) |
| **LiveOSCDispatcher** | Maps incoming OSC addresses to Receive bindings; applies values to actors (light, transform, audio, MPC, post process, generic) |
| **LiveOSCTransmitter** | Reads properties from Transmit bindings; sends via Client. Supports intervals and on-change. |
| **LiveOSCPropertyResolver** | Resolves generic property paths (`ComponentName.Property.SubProperty`) including `RootComponent` |
| **LiveOSCTypes** | `FLiveOSCRangeMap`, `FLiveOSCReceiveBinding`, `FLiveOSCTransmitBinding`, config structs |
| **LiveOSCBlueprintLibrary** | Blueprint helpers |
| **LiveOSCActorUtils** | `LiveOSC_GetActorLabel()` for editor/runtime |

### Editor Module (LiveOSCEditor)

| File | Role |
|------|------|
| **LiveOSCEditorModule** | Registers LiveOSC tab, property row context menu, `FLiveOSCEditorTransmitTickable` (drives transmit in editor when not in PIE) |
| **SLiveOSCPanel** | Slate panel: connection, exposed list, incoming/outgoing bindings, output preview |
| **LiveOSCPanelWidget** | UMG widget version of the panel |
| **PropertyExposeSubsystem** | Tracks which properties are exposed for LiveOSC |
| **LiveOSCEditorModule (property row)** | “Expose to LiveOSC” / “Unexpose” on Details rows |
| **SPropertyPickerPopup** | Popup to pick actors/properties for bindings |
| **LiveOSCPropertyPickerTypes** | `FLiveOSCPropertyCandidate`, conversion to bindings |

### Data Flow

**Receive (OSC → Actor):**

```
UDP → UOSCServer → OnOscMessageReceived → Manager::OnOSCMessageReceived
  → Dispatcher::Dispatch(address, value)
  → AddressIndex lookup → Receive binding
  → RangeMap.Apply(value)
  → ApplyToActor (Light/Transform/Audio/MPC/PostProcess/GenericProperty)
```

**Transmit (Actor → OSC):**

```
Editor: FLiveOSCEditorTransmitTickable::Tick
  → Manager::ProcessOutgoingTransmit
PIE:    TransmitterComponent::TickComponent
  → ProcessFrame
  → ReadPropertyValue (per binding)
  → OutRangeMap.Apply
  → ClientComponent::SendFloat / SendBundle / SendMultiArg
  → UOSCClient::SendOSCMessage / SendOSCBundle
```

**Actor resolution (Transmitter & Dispatcher):**

1. Use `TargetActor.Get()` only if actor is in the current `GetWorld()`.
2. Otherwise search by `CachedActorLabel` in the current world.
3. Prevents reading from the wrong world (e.g. editor vs PIE).

### Dependencies

- **LiveOSC**: Core, CoreUObject, Engine, UMG, **OSC**, PropertyPath, Slate, SlateCore, InputCore
- **LiveOSCEditor**: LiveOSC, EditorSubsystem, PropertyEditor, UnrealEd, Bluility, LevelEditor, EditorFramework, **OSC**, WorkspaceMenuStructure, ToolMenus
