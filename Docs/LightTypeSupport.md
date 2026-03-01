# LiveOSC Light Type Support

## Supported Light Types

| Light Type | Intensity | Color (R/G/B) | Temperature | Type-Specific Properties |
|------------|-----------|---------------|-------------|---------------------------|
| **Point Light** | Yes | Yes | Yes | Via GenericProperty (Details panel) |
| **Spot Light** | Yes | Yes | Yes | InnerConeAngle, OuterConeAngle via GenericProperty |
| **Rect Light** | Yes | Yes | Yes | SourceWidth, SourceHeight, BarnDoorAngle, BarnDoorLength via GenericProperty |
| **Directional Light** | Yes | Yes | Yes | Via GenericProperty |
| **Sky Light** | Yes | Yes | N/A | IndirectLightingIntensity, etc. via GenericProperty |

All standard UE5 light actors (Point Light, Spot Light, Rect Light, Directional Light, Sky Light) are supported. Use **Add from list...** in the LiveOSC panel and pick the desired property from the Details-panel-visible list.

## IES Lights

Point and Spot lights can use IES (Illuminating Engineering Society) profiles for physical light distribution:

- **Intensity, Color, Temperature** – Fully supported via OSC.
- **IES Profile asset** – The IES texture/asset reference cannot be bound (object references are not supported). Use the Details panel or Blueprint to assign the IES profile; OSC can still control intensity and color.

## Materials on Lights

### Light Function Material

Lights can use a **Light Function** material to shape the light output. The material asset reference itself cannot be bound via OSC.

**Workaround:** Use a **Material Parameter Collection (MPC)** for any scalar/vector parameters you need to drive from OSC. Expose those parameters in the light function material and bind the MPC parameters in LiveOSC.

### Fixture Mesh Materials

If the light fixture has a mesh (e.g. a bulb) with a material:

- Parameters on **Material Parameter Collections** – Supported; bind via MPC in LiveOSC.
- Parameters on **Dynamic Material Instances** – Not directly supported. Use MPC as an intermediary, or drive the parameters via Blueprint from OSC.

## Binding to Specific Components

When an actor has multiple components, the property picker lists them by component name (e.g. `PointLightComponent0`, `RectLightComponent0`). Pick the exact property path (e.g. `RectLightComponent0.SourceWidth`) to bind to a specific component.
