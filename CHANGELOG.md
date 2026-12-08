# Changelog

All notable changes to this project will be documented here.

## [Unreleased]

### Changed

- Packages are now also built for Windows and Linux dedicated servers
  (`Config/Alpakit.ini`). Multiplayer is still untested.
- The search for targets queries each endpoint column separately instead of
  one box around the whole blueprint, so the work no longer grows with the
  blueprint's footprint. The server skips the search when a placement
  connected nothing in the preview. The Verbose `update timing` line now also
  reports the largest number of world endpoints searched.
- The Verbose `update timing` summary is followed by two lines that split the
  preview time into target search, preview lift creation, preview lift
  rebuilds and vanilla placement checks, in total and for the slowest update.
- A preview lift that vanilla rejects is no longer rebuilt and revalidated on
  every update while nothing changed. Like accepted lifts, its result is now
  reused until the blueprint or target moves or something is built or
  removed. In the test fixture this was most of the preview time.
- Two targets at the same distance in one column are now ordered by position
  instead of by object name. In multiplayer the server repeats the search, and
  a buildable placed during the session can have a different name on the
  client and the server, so the two could pick different targets.

### Fixed

- Endpoint positions count as the same column or height within 2 cm instead
  of having to match almost exactly. Positions loaded from a save are single precision, so a
  blueprint placed onto something built in an earlier session could find no
  target, and stacked blueprints (up to 2.4 mm apart) connected only some of
  their lifts. Found and fixed by benvrakas in Conveyor Lift Auto-Connect Plus
  1.1.0 and 1.1.2.
- Multiplayer: a client could not place a large blueprint with many lift
  seams. The placement request went over the game's 64 KB limit and was
  silently dropped. The construct message now carries one bit per endpoint,
  the server repeats the seam search, and bridge previews are left out of the
  message. An Error is logged when a placement request is over the limit.
  Found and fixed by benvrakas in Conveyor Lift Auto-Connect Plus 1.1.1 to
  1.1.6. Client and server must run the same mod version.
- A preview lift no longer stays shown as connected after something is built in
  its path while the blueprint stands still (for example by another player).
  The cached preview validation is now dropped whenever a buildable begins or
  ends play; before, the lift was only rejected at construction and the player
  got no lift.
- Candidates in one column are ordered by their exact distance. The 2 cm
  tolerance in that comparison made the order of near-equal candidates
  undefined.
- Endpoint heights are no longer narrowed to single precision before they are
  compared, which could misjudge level endpoints and intervening blockers far
  from the map origin.

## [1.0.6] - 2026-11-21

### Fixed

- Rebuilt against the game headers for build CL520140 (SML 3.12.1). Under that
  build, 1.0.5 read conveyor lift connections and attachment directions from
  outdated memory offsets, so it rejected every bridge it had previewed and
  built none. No source changes; saves and blueprints carry over unchanged.

### Changed

- Requires game build CL520140 or later and SML 3.12.1 or later.

## [1.0.5] - 2026-11-09

### Fixed

- Generated bridges and direct seams are re-registered with the buildable
  subsystem after linking, so they join the conveyor bucket and chain of the
  side that already existed in the world. Previously the save stored two chain
  actors on one connected path at each seam, which could crash the next load
  (#4).
- The post-construct audits now fail when a seam conveyor's bucket differs from
  its neighbors'.

### Changed

- Blueprint placement no longer spawns a bridge hologram for every open
  vertical endpoint; bridges are spawned only for endpoints with a target. This
  removes a freeze that grew with the number of lifts (several seconds for 32).
- World endpoints are gathered once per preview update, and a bridge whose
  inputs have not changed is not reconfigured every frame.
- Verbose timing lines for initialization, construction and preview updates.

## [1.0.4] - 2026-09-22

### Fixed

- Coincident/direct blueprint seam connections now receive final geometry,
  continuation-remap, connection-state, and transport-direction validation
  after the blueprint actors have been constructed.
- Direct connection finalization is transactional: Floor Hole bookkeeping,
  temporary direction restoration, and a newly created reciprocal link are
  rolled back when any immediate post-condition fails.
- Blueprint-owned attachment ports in the direct path now restore and verify
  their persisted pre-`BeginPlay` transport role, matching generated bridges.
- Plugin version metadata now reports `1.0.4` instead of the stale `1.0.2`.

### Diagnostics

- Added explicit direct preflight/finalization reasons and a verbose next-tick
  audit of reciprocal links, Floor Hole backreferences, conveyor buckets, and
  saved/tick-group chain ownership.

## [1.0.3] - 2026-09-18

### Fixed

- Generated Conveyor Lift finalization now preflights both endpoints before the
  lift is constructed and revalidates both sides before either factory
  connection is committed.
- A rejected or incomplete finalization can no longer leave a returned bridge
  with only one reciprocal factory connection or stale Floor Hole bookkeeping.
- Blueprint-owned Floor Hole continuations are explicitly remapped by buildable
  index and physical connection slot and checked against the constructed Floor
  Hole's passthrough reference before linking.

### Diagnostics

- Added a read-only next-tick audit of reciprocal links, Floor Hole
  backreferences, conveyor bucket membership, and saved/tick-group chain actor
  ownership for every generated bridge.

## [1.0.2] - 2026-08-15

### Fixed

- Attachment ↔ attachment capability checks now evaluate blueprint-owned
  vertical attachment ports at their resolved preview-world transforms when
  vanilla has not created a duplicated preview connection. Compatible placement
  extensions therefore receive the same endpoint geometry used for final
  construction.

## [1.0.1] - 2026-08-15

### Changed

- Attachment ↔ attachment candidates now use the real Conveyor Lift hologram's
  runtime connection capability instead of being rejected categorically.
- Compatible placement extensions such as `VerticalLogisticsQoL` can therefore
  enable attachment ↔ attachment blueprint bridges without a hard dependency;
  vanilla-only behavior remains fail-closed.
- Pre-`BeginPlay` direction restoration now handles a blueprint-owned attachment
  in either lift placement slot.
- Initial target discovery now searches complete vertical endpoint columns,
  eliminating blueprint-bound-dependent reach while leaving length validity to
  the real vanilla Conveyor Lift hologram.
- Vertical connection states now drive the vanilla blueprint automatic-link
  representation and reset it when a candidate is lost.

## [1.0.0] - 2026-08-09

Initial public release.

### Added

- Automatic Conveyor Lift bridges across blueprint boundaries.
- Floor Hole ↔ Floor Hole support.
- Floor Hole ↔ vanilla-compatible conveyor-attachment support.
- Capability-based support for normal, Smart/Programmable Splitters, normal
  Mergers, Priority Mergers, and compatible future/modded variants.
- Blueprint-side-first lift-tier selection.
- Upward and downward flow support.
- Symmetric no-endpoint-tunneling behavior.
- Vanilla Conveyor Lift constructibility/soft-clearance parity.
- Pre-`BeginPlay` restoration of blueprint-owned attachment connection roles.
- Construct-message serialization for deterministic bridge intent.
- Detailed regression fixture and diagnostic logging.

### Known limitations

- Multiplayer and dedicated servers have not been tested and are not advertised
  as supported in this release.
