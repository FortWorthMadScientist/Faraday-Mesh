# Faraday Mesh

A T-Deck and T-Deck Plus handheld mesh terminal project. The working interface name is **Forge MeshDeck**.

## Direction

- Select MeshCore or Meshtastic on the device, with one active LoRa network at a time.
- Keep independent profiles, identities, channels and message histories.
- Provide a touchscreen, keyboard and trackball interface with radio diagnostics and offline maps.

## Project status

Revision A is a design baseline. The [controller bench prototype](firmware/controller/README.md) passes host tests and builds for the T-Deck target. It is a serial-only simulation with no radio or display integration. Hardware validation and protocol integration remain outstanding.

## Design

Read the [Revision A design specification](docs/design/Forge_MeshDeck_Design_Specification_RevA.md) for requirements, first-test scope, acceptance tests and open engineering decisions.

## Operations manual

The [illustrated Operations Manual Rev A](docs/operations/Forge_MeshDeck_Operations_Manual_RevA.md) documents the planned screens and navigation. Screen illustrations will be replaced or updated as hardware testing confirms the interface.

## Next milestone

1. Review the source candidates and their licenses.
2. Integrate real radio adapters and persistent profiles.
3. Verify single-network switching and interoperability with known-good nodes.
4. Add dashboard signal colors and input navigation, then expand in measured increments.

## Attribution

The design references MeshCore, Meshtastic, WadaMesh, Squatch Mesh, SquachWatch and Scooby Deck. See the specification for links. Any imported upstream code must retain its applicable license and notices. A license for original project contributions remains to be selected.
