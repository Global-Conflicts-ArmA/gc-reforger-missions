<p align="center">
    <img src="https://content.globalconflicts.net/ArtAssets/logo_black_text.png" width="1024">
</p>
<p align="center">
    <a href="https://github.com/Global-Conflicts-ArmA/gc-reforger-missions/releases/latest">
        <img src="https://img.shields.io/badge/Version-1.0.2-blue.svg" alt="Global Conflicts Reforger mission repo version">
</p>

# gc-reforger-missions

[GC Missions](https://reforger.armaplatform.com/workshop/62D55563549DA97A-GlobalConflictsMissions) is a repository of Arma Reforger missions created by and for the Global Conflicts community.

## Contributing

Information on how to contribute can be found in the [GC Missions Wiki](https://github.com/Global-Conflicts-ArmA/gc-reforger-missions/wiki).

## Dependency ownership

Missions owns mission worlds, headers, terrain-specific navigation/map data and
mission-specific scripts/configuration. Vehicle, weapon and unit overrides belong
to GC Units; shared systems belong to GC Core. The relocated Core mission data
retains its GUIDs. Update all three Dev checkouts together.

Open GC Workshop for authoring. GC Missions Dev declares the base game, Core Dev
and Lobby Dev. The server selects a mission from this shared addon using its
existing header GUID. For each reviewed header, `m_aRuntimeAddonIds` lists the
providers of the saved world, layers and nested assets, including Units for
shared loadouts. Script-selected equipment and frameworks also need explicit
requirements. Refresh these lists after changing the mission or its loadouts.

Race Day Kunar and Ruha include Units for their playable groups and low-ejection
motorbikes. Kunar selects Kunar Province and Ruha selects Ruha and WCS Little
Birds. See the [launcher and authoring commands](https://github.com/burn0ut7/gc-lobby/blob/main/external/source/mission-launcher/README.md).
