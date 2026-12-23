# What's New in Simu5G

## Unreleased

**Non-terrestrial networks.** The new `Simu5G_NTN` feature adds NR cells served
through a transparent (bent-pipe) satellite, in geostationary or in low Earth
orbit. It is disabled by default, requires GeographicLib (see `INSTALL.md`), and
does not change the results of other networks. It includes:

- nodes: `NtnGNodeB`, `NtnGateway`, `Satellite` and `NtnNrUe`, with the
  `NtnBinder` and `NtnRadioMedium` network-level modules;
- the channel of the service and of the feeder link (3GPP TR 38.811), and the
  antennas of satellites and gateways (TR 38.821);
- satellite mobility: a geostationary position, or an orbit computed from a TLE
  with SGP4. There is no service while the satellite is below the lowest
  elevation of the cell;
- propagation delay, and what copes with it: uplink grants timed on the round
  trip, H-ARQ with up to 32 processes and with the feedback disabled for some of
  them, and MAC and RLC timers derived from the round trip;
- `WorldMapVisualizer`, an optional module that shows the satellites on a world
  map in Qtenv (see `GeoSatMap` and `LeoSatMap`). It does not change the results.

Handover and interference between satellite links are not supported. There are
examples in `simulations/nr/ntn_smoke`, and tests in `tests/ntn`.

## v1.9.0 (2026-12-09)

Since version 1.3.1, the overhaul of Simu5G has reworked and extended most of
the protocol stack above the radio: the control plane, QoS and bearers, PDCP
and RLC, the PDU sessions and the core network. The radio part only got targeted fixes
along the way, and an audit of the propagation formulas in 1.7.0. This
release is the first to take on the radio stack as a whole, and it is a
substantial one: the test suites alone grew from 43 to 215 tests. It has
three parts.

**The radio medium.** The radio stack is restructured around a network-level
radio medium, shaped after INET's, with the same division of responsibilities:
the medium models signal propagation (path loss, shadowing, fading,
interference), and each node models its own radio (antenna, receiver noise,
reception decision). In 1.8.x every node held part of the channel model, and
their independent decisions about the physical environment, such as whether a
link has line of sight, did not add up to one consistent view of it. The
release is transitional in this respect: the physical environment itself has no
model yet. This is groundwork for running Simu5G on INET's own radio medium,
with its physical environment model, in a later release.

**A systematic review of the radio stack.** The channel model was reviewed
against the 3GPP propagation studies it implements (TR 38.901, TR 36.873 and
TR 36.814), and the PHY and the MAC around it were reviewed with it. Its
formulas and mechanisms got unit, module and physics tests, with the expected
values taken from the specifications wherever they give them. The review found
defects in the released code; this release fixes most of them, and
configurations that 1.8.x accepted but did not honor now stop with an error
message. For every fix, its effect on the results of the shipped examples was
measured. Most of these defects are described one by one in the GitHub issues
of the v1.9.0 milestone, each saying who is affected, how the results change
and why the new results are right:
https://github.com/Unipisa/Simu5G/issues?q=is%3Aissue+milestone%3Av1.9.0

**The Indoor Factory scenario.** The TR 38.901 model gains the Indoor Factory
(InF) scenario, for private 5G networks in factory halls, in its five
sub-scenarios, with an example network.

Almost every configuration's results change; "How the medium changes results"
and "How the fixes change results" below say how. Ini files written for 1.8.x
need the changes under "Upgrading from 1.8.x". What the model still does not
do, including the deviations the review found and left open, is listed under
"Known limitations".

This release, like all releases since v1.3.1, was developed by Andras Varga
and the OMNeT++ Core Team. Most of the radio medium refactoring was done by
Attila Torok.

This release requires INET-4.7.0 and OMNeT++ 6.4.0 or 6.5.0 (unchanged from
v1.8.2).

### The radio medium

Propagation, the per-link channel state, interference and the SINR moved from
the PHYs' channel models into a `CellularRadioMedium` module, and every PHY leg
got an INET-style radio (`CellularRadio` with a transmitter and a receiver, and
the NIC's antenna) that holds its link budget and decides its receptions. The
channel of a link is now one realization, kept by the medium and evaluated the
same way from both of its ends; in 1.8.x every NIC's channel models drew their
own LOS states and shadowing, so the two ends of a link, the carriers of a
cell, the two radios of a UE and co-sited cells could each see a different
channel. A link now also takes the positions of its two antennas and the
deployment of its base station: an antenna has a position, a link's path loss
takes the heights of its two antennas and the scenario of its base station, and
the cells of a site share their large-scale channel state.

The division follows INET: the medium models the propagation of the radio wave
(path loss, LOS state, shadowing, fading, interference) and computes the SINR
with the devices' values; the antenna, the receiver noise, the reception
decision and the stack above belong to the devices. The physical environment
the wave travels through is not yet a model of its own, which makes this
release transitional: it is described by node parameters (a base station's
`scenario`, `buildingHeight`, `streetWidth`, clutter and `site`, a UE's
`insideBuilding`) and by random draws (the LOS state, an indoor UE's distance
from the wall), on flat ground. With INET's radio medium, in a later release,
these move to a physical environment module, which answers such questions as
whether a link has line of sight, from geometry or from the studies'
statistics.

- Every network has a `radioMedium: CellularRadioMedium` submodule (exactly
  one, named `radioMedium`), which replaces `channelControl`. The medium keeps
  the registry of the radios and of their transmissions, delivers the base
  stations' beacons, keeps the channel state (the LOS state and the shadowing
  once per site and UE, for all carriers; the Jakes fading paths once per link
  and carrier; all shared by both ends), and holds the channel models, one per
  component carrier and RAT (`radioMedium.channelModel[k]` for LTE,
  `radioMedium.nrChannelModel[k]` for NR).
- Every PHY leg has a radio: `cellularNic.radio`, and `cellularNic.nrRadio` for
  a UE's NR leg (a gNB's NR leg is `cellularNic.radio`): a `transmitter` and a
  `receiver` (noise figure, cable loss, the error model, the reception
  decision and the SINR statistics). Frames pass through the radio, which
  registers each transmission with the medium.
- The antenna is the NIC's, shared by its radios: `cellularNic.antenna` (gain,
  direction, boresight, and its position: the height above the node,
  `antenna.mobility.offsetZ`, 25 m on a base station and 1.5 m on a UE by
  default). A radio is where its antenna is.
- External cells, background cells and background UEs have radios too
  (`CellularPhantomRadio`: an antenna of its own, `radio.antenna`, and a
  transmitter, no receiver, as their receptions are not simulated), so every
  transmitter on the medium has a position and a link budget of its own.
  `ExtCell` became a compound module (mobility, radio, and the allocation logic
  as `allocator`); its parameters keep their names, except `numBands`, now
  `numResourceBlocks`, and it has the deployment parameters of a base station
  node (`scenario`, `buildingHeight`, `streetWidth`, the Indoor Factory
  clutter, `site`).

#### The deployment of a link

- **Heights.** The path loss formulas take the heights of the link's two
  antennas above the ground (z = 0) instead of one base station height and
  one UE height per carrier. An antenna's height is its node's z plus
  `antenna.mobility.offsetZ`, so with the defaults (25 m, 1.5 m) and nodes on
  the ground the heights are what the old parameters' defaults were. UEs at
  different heights, and cells of different heights on one carrier, can be
  modeled. The distance of a link is now measured between the antennas, so
  it includes the height difference.
- **Scenario per cell.** `scenario`, `buildingHeight` and `streetWidth` are
  now parameters of the base station node (they were the channel model's), and
  a link is evaluated in the deployment of its base station end. A macro cell
  and a small cell on one carrier, or a background cell of another kind than
  the cells around it, can be modeled. The building height defaults to the
  studies' value for the scenario: 5 m in a rural, 10 m in a suburban and 20 m
  in an urban macrocell (it was 20 m in every scenario, so a rural or suburban
  cell that does not set it changes its path loss). The TR 38.901 rural
  formulas now take the building height and the street width, which they
  ignored.
- **Sites.** Base station nodes that give the same `site` name are the sectors
  of one site: a UE's links to them now share one LOS state and one shadowing
  realization, as TR 38.901 has it, where each cell drew its own, and differ
  by the antenna patterns only. Without a name every cell is a site of its
  own. The cells of a site must stand at one position and be in one scenario.
- **A link between two UEs (D2D)** has no base station, but is evaluated with
  the base station formulas. It takes the scenario of the receiving UE's
  serving cell, the base station height the studies give for that scenario
  (10 m in an urban microcell, 25 m in an urban macrocell, 35 m in a suburban
  or rural macrocell, 3 m in an indoor hotspot), and the lower of the two UEs'
  antenna heights. 1.8.x took 25 m in every scenario, so with the default
  heights only the urban macrocell computes as before.

#### How the medium changes results

The medium changes the results of almost every configuration by itself, in the
ways below; each is a deliberate change. What the fixes of the review change is
under "How the fixes change results" and in the issues.

- **One channel per link.** A link's LOS state, shadowing and Jakes fading
  paths are kept once per link, shared by both ends and every channel model
  evaluating it, instead of per node or per channel model instance. A
  downlink CQI is now computed on the same realization the UE then decodes
  through (in 1.8.x the two shared the shadowing and the fading, but each
  drew its own LOS state), and the uplink of the same pair of nodes is faded
  by the same paths.
- **Large-scale state per site and UE, for all carriers.** The LOS state and
  the shadowing are the same on every carrier, for both radios of a dual-stack
  UE and for the cells of one site; only the fast fading is drawn per carrier.
  A UE on two carriers of one cell used to have two independent shadowing
  values, which read as frequency diversity: a UE deep in a shadow on one
  carrier was typically out of it on the other.
- **Redrawn by displacement.** A link's shadowing is decided again when either
  end has moved farther than the correlation distance from where it was
  decided, not by elapsed time and speed; the LOS state, which already
  followed the UE's displacement, now follows either end's.
- **A certain loss now takes a random draw,** like every other reception
  decision; it took none (a certain loss: CQI 0, or an SINR below the BLER
  curves). Its outcome is the same; the extra draw shifts the random number
  sequence of the configurations that have such receptions.
- **When and where a link is evaluated.** A reception is now evaluated where
  both radios were as its transmission began, with the fading at the
  transmission's start; positions are now read from the mobility at the
  instant they are needed; and the Doppler speed is now the mobile end's, from
  its mobility, where it was estimated from position samples.
- **Interference.** A reception now sees the interference of the slot just
  completed and a CQI that of the slot completed last; only transmissions on
  the reception's bands interfere, each evaluated once, in the order they were
  created, and with the receiver's channel model.
- **Indoor UEs.** A UE's distance from the building wall and the random term of
  its penetration loss are drawn once per radio, not per carrier or per
  evaluation (so the two radios of an NR UE draw separately); the penetration
  loss is now always the UE end's, and on a D2D link the receiver's. The UMa
  environment height h_E (in the breakpoint distance; random only for UEs above
  13 m and farther than 18 m) is now drawn once per link with its LOS state,
  not at every evaluation, and not at all where its outcome is certain.
- **External and background cells.** Their interference now goes through the
  same computations as any cell's, with the channel model's path loss, the
  radios' link budget, a LOS state of the interfering link's own, and
  shadowing as on any other link. A background cell's UEs' CQIs are now
  computed by the medium's channel model of the cell's RAT, and they take that
  model's interference switches: `**.downlinkInterference` and
  `**.uplinkInterference`, off by default, where
  `BackgroundCellChannelModel`'s were on. So with the defaults a background UE
  no longer sees the real cells' interference, which raises its SINR (by about
  8 dB, without fading and shadowing, in the NR tutorial's background cell);
  set the two switches to restore it. The change from TR 36.814 to TR 38.901
  for an NR cell moves its path loss by little (0.02 dB at 300 m, NLOS). A
  background UE's link now has one shadowing realization, used in both
  directions, and a background UE's uplink is now on the medium whether or not
  `uplinkInterference` is on.
- **Ideal channel.** An `IdealChannelModel` without rate keys now loses
  nothing; it lost 10 % of the first transmissions (`per`'s default, inherited
  from `LteDummyChannelModel`, which was renamed to `IdealChannelModel` in
  1.7.0). The ideal channel now only gives a fixed large SINR, and whether a
  frame is lost is decided by the receiver's error model, so a rate set as
  before is silently ignored unless the receivers' error model is
  `ConfiguredRateErrorModel`. (see "Ideal channel" under "Configuration
  changes")
- **INET's event structure.** A transmission now ends with an event at the
  transmitting radio and a reception on a timer of the receiving radio, as in
  INET; a beacon frame now carries a packet of 24 bits (the size of a master
  information block). These move event counts, not results.

#### New examples

`simulations/nr/three_sector` and `simulations/lte/three_sector`: a
three-sector site, the reference macro layout. Three gNBs (eNodeBs) on one
mast with sectorial antennas 120 degrees apart and one `site` name, an X2
mesh between them, and UEs circling the mast, each handing over from sector
to sector. Networks: `ThreeSectorSite_Standalone` and `ThreeSectorSite`.

### The review of the radio stack

The review covered the channel model against the propagation studies it
implements (path loss, LOS probability, shadowing, building penetration, fast
fading, correlation distances, the studies' ranges of validity), the PHY around
it (interference and SINR, the CQI, the reception decision on the BLER curves,
the beacons and handover), and the MAC where it allocates resources (carrier
aggregation, band limits, H-ARQ retransmissions).

The tests the review added stay with the code. Unit tests (`tests/unit`) check
the formulas against the specifications' tables; module tests (`tests/module`)
run a configuration and check what it does, or that it is rejected with the
intended message; physics tests (`tests/physics`) grade the statistics of a
simulation against closed-form expectations. A known deviation is pinned by a
test of what the model does, next to a test that asserts the specification and
is expected to fail until the deviation is fixed.

#### How the fixes change results

By what a study simulated, these are the changes to look at; the GitHub issue
cited with each item has the details and the measured effect.

- **Any stochastic channel: link distances.** Links now run between antennas at
  25 m and 1.5 m, not between the nodes, so they became a little longer (1.7 dB
  more path loss at 50 m in a TR 38.901 urban macrocell without line of sight).
  The formulas already assumed these heights, but took the distance between the
  nodes, which most networks place at z = 0. (issue #340)
- **Any stochastic channel: CQI and reception.** The CQI and the reception now
  read the BLER curves at the exact SINR, where the CQI rounded it to whole dB
  and the reception truncated it, so the two read the curves at different
  points; and the top CQIs (11 to 15) keep their error floor, which the lookup
  used to read as 0 (downlink CQI median -0.8 % in the examples it changes).
  The H-ARQ error rates move slightly: reading the exact SINR lowers them above
  20 dB and raises them below 0 dB, while the error floor raises the downlink
  one above 20 dB a little. (issues #350, #351)
- **Carriers that do not set their width.** A component carrier now has 25
  resource blocks by default (5 MHz at 15 kHz); it had 6, the LTE 1.4 MHz
  channel, which NR does not have. A carrier does not know which RAT uses it,
  and 25 is the more common of the two widths that LTE and NR both have at
  15 kHz (the other is 15). A configuration that never set `numBands` (now
  `numResourceBlocks`) now runs on a carrier about four times as wide;
  `**.numResourceBlocks = 6` keeps the old width. The default of background and
  external cells changed the same way, so that they still fit their carrier (a
  cell wider than its carrier is now an error). (see "Configuration changes")
- **Handover.** Handovers happen earlier, because the handover condition
  changed. A UE hands over when another cell's beacon beats the serving cell's
  by a margin. In 1.8.x the margin was the serving cell's beacon SINR in dB
  divided by `hysteresisFactor` (10), which does not act as a margin: it depends
  on the noise floor, shrinks toward the cell edge and is negative below 0 dB;
  in the examples it came to roughly 3 to 6 dB. It is now a margin in dB,
  `hysteresis`, 3 dB by default (in `lte/test_handover` `VoIP-DL` a UE hands
  over at 1.05 s instead of 2.05 s). A beacon is now measured against the noise
  only, so the decision compares the cells' received signals; it used to count
  the interference of external and background cells, but not that of real
  cells. (issues #345, #346)
- **Carrier aggregation.** A UE is now served on all its carriers in a slot, so
  a single UE gets up to their summed capacity; in 1.8.x the scheduler gave a
  UE at most one carrier per slot, so a second carrier added nothing to it. A
  study that compares one carrier with two changes the most. (issue #341)
- **External cells at the default `FULL_ALLOC`.** They interfere now; in 1.8.x
  they added no interference at all, as the code meant to mark all their bands
  occupied left them all free. In `lte/multicell` `InterferenceTest` they cost
  the near cell's UEs 9.1 to 14.6 dB of downlink SINR.
  `**.extCellInterference = false` reproduces 1.8.x. (issue #333)
- **Background cells and background UEs.** The links of a real cell's
  background UEs, and the interference of external and background cells at real
  UEs, are now shadowed, as a background cell's own UEs already were; this
  widens the spread of the background UEs' SINR (standard deviation 9.9 to
  11.0 dB in `nr/bgTraffic`); and background UEs of different cells no longer
  share channel state, which they did because the k-th background UE of every
  cell had the same node id. (issues #335, #344; see "How the medium changes
  results")
- **Sectorial antennas.** The pattern now applies to the uplink too, to the
  signal and to the interference (it applied to the downlink only, so a sector
  heard a UE behind it as strongly as one in front of it); the azimuth no
  longer depends on the antenna heights (it was computed with the 3D distance,
  so a UE due north of a 25 m mast, 50 m away, was placed 25 degrees off); and
  the sectors of a site (base stations with the same `site` name) now share the
  LOS state and the shadowing, which each drew on its own, so which sector
  serves a UE follows the geometry, not the difference of the draws.
  (issues #338, #339, #342)
- **Moving UEs, with shadowing or `dynamicLos`.** The shadowing and the LOS
  state are redrawn at the study's correlation distance for the scenario (10 m
  in UMi LOS, 120 m in RMa NLOS, ...) instead of 50 m everywhere, the default
  of `correlationDistance`, which, when set, still replaces both. (issue #343)
- **Indoor UEs.** An indoor UE now gets a penetration loss only where the study
  defines one (an error otherwise; in 1.8.x it got one the study does not
  define, as in TR 38.901's indoor hotspot, or none at all, under TR 36.814 and
  outside UMa under TR 36.873), the outdoor-to-indoor shadowing sigma of the
  studies (7 dB, 8 dB in RMa) instead of the outdoor one (4 or 6 dB in UMa),
  the LOS probability at the distance outside the building instead of the whole
  2D distance, and, under TR 38.901's multi-frequency model, an indoor distance
  that is the smaller of two draws instead of one (mean 8.3 m instead of 12.5 m
  in UMa and UMi). In the `channelmodel` `Penetration` examples, the fixes of
  issue #352 alone raised the indoor UE's downlink SINR by 5.5 to 10 dB.
  (issues #348, #352)
- **Rural and suburban cells without `buildingHeight`.** The building height
  now defaults to the studies' value for the scenario, 5 m in a rural and 10 m
  in a suburban cell; it was 20 m, the urban macrocell's value, in every
  scenario. The TR 38.901 rural formulas also take the building height and
  street width now, which they ignored, using 5 m and 20 m. In `channelmodel`
  `SMa-36814` the UE's SINR went from 8.0 to 15.0 dB. (issue #349)
- **Uplink interference between cells, with mixed numerologies or bursty uplink
  traffic.** Interference that was lost is now counted: lower uplink SINR on
  the slower carriers and after idle gaps. The record of the previous slot's
  uplink transmissions was advanced at every tick of the fastest carrier, and
  after an idle gap of two slots a second time within one slot, so on a slower
  carrier, and in the first slot after a gap, the other cells' transmissions
  were missing from it. (issue #336)
- **Uplink scheduling with several UEs, and retransmissions.** One UE's
  allowed-band restriction (with the default `pilotMode`, a UE asking for a
  grant by RAC may only get the bands at or above its average CQI) no longer
  applies to the UEs scheduled after it in the slot, and a retransmission is
  now booked on the bands it was computed for, on its own carrier and within
  the bands the UE may use. Most statistics move by 1 % or less; with two
  carriers, an uplink retransmission on the second one now waits for that
  carrier's blocks, where it could be booked on another carrier's (in
  `nr/test_multiCarrier` the uplink delay rises by about 10 ms). (issues #354,
  #355)
- **LTE uplink retransmissions.** Fixed a bug that caused stalls in uplink
  traffic when H-ARQ retransmissions were involved. The eNodeB never granted
  an uplink retransmission (it removed the PDU of a failed reception before
  its scheduler looked for it), and a UE retransmits only on a grant. So a MAC
  PDU that the eNodeB could not decode went out again only when a grant for
  new data happened to fall on a subframe of its H-ARQ process, which took
  hundreds of milliseconds with periodic traffic; the eNodeB's RLC held back
  the packets sent after it until then, and delivered them in one burst. The
  PDU is now retransmitted 8 ms after the failed attempt: the stalls are gone,
  maximum delays and jitter are much lower, and mean delays somewhat lower (in
  `lte/demo` `SchedulersTest` the mean uplink RLC delay goes from 12.25 to
  9.93 ms). In LTE uplink the eNodeB also schedules the retransmissions of a
  subframe before its RAC grants now; the RAC grants could take their blocks,
  which delayed a retransmission by another 8 ms. NR uplink is not affected.
  (issue #358)
- **The `rcvdSinr` statistics.** Their means now include the receptions lost
  for certain (CQI 0, or below the curves), which they left out because the
  reception decision returned before recording them, so they are lower where
  such receptions occur, by a lot where there are many (in `lte/x2`
  `X2-Mesh-balanced`, a UE's mean was 29.7 dB in 1.8.1, that of its receptions
  3.3 dB); nothing else changes. (issue #334)
- **Setup-specific, smaller:** a multi-carrier cell interfering with downlink
  data, which counted as occupying a band if it occupied the band of that index
  on any of its carriers (issue #337), UEs above 13 m in a TR 36.873 urban
  macrocell, whose probability of an environment height of 1 m ignored the
  distance (issue #353).
- **Configurations that now stop** were accepted by 1.8.x but not honored; see
  "What is now an error". (issues #347, #356)
- **Still open:** a comparison of LTE against NR at equal SINR is not
  meaningful: NR chooses its CQI on the LTE BLER curves, but sizes its
  transport blocks from the 256QAM MCS table, which favors NR; see "Known
  limitations".

### The Indoor Factory scenario

The TR 38.901 model now has the Indoor Factory (InF) scenario, for a private 5G
network in a factory hall, in its five sub-scenarios: `scenario` takes
`INDOOR_FACTORY_SL`, `_DL`, `_SH`, `_DH` and `_HH` (S or D: sparse or dense
clutter; L or H: the base station antenna below or above it; HH: both ends
above it). The base station node describes the hall's clutter with
`clutterDensity`, `clutterHeight` and `clutterSize` (r, h_c and d_clutter of
Table 7.2-4), which default by the sub-scenario to the calibration values of
Table 7.8-7. The scenario has the path loss and the shadowing sigma
(Table 7.4.1-1), the LOS probability (Table 7.4.2-1) and the correlation
distances (Table 7.5-6 Part-3, Table 7.6.3.1-2). A link's antennas must be
where Table 7.2-4 places them relative to the clutter height (checked like the
other heights; `tolerateHeightViolation` switches it off). An NLOS link in
InF-HH, which is all LOS, and an indoor UE in an InF cell are errors. What the
scenario does not have: InF fast fading (the delay spread is one `delayRms` per
carrier and RAT, no Ricean component, no moving scatterers), the size of the
hall, and D2D links.

The example network is `simulations/nr/indoor_factory`: a factory hall of
120 m x 60 m with two gNBs on one carrier and four AGVs driving a track and
handing over between them, in each of the five Indoor Factory sub-scenarios.

### Other fixes

Most of the radio and MAC fixes of this release are described in a GitHub issue
of their own; see "How the fixes change results" above. Most of the fixes
below have none:

- **Radio link failure with RLC AM.** Fixed a bug that caused a simulation to
  stop with an error when the radio link of an RLC AM bearer failed, as
  happens on a lossy channel. The error was `std::out_of_range: map::at`,
  `No logical channel configuration for MacCid(...)` or `H-ARQ TX: feedback
  is not for the pdu in this unit`. The failed link was released at once,
  which could fall between the MAC asking RLC for a PDU and getting it, and
  frames in the air at the release were still received. The link is now
  released when the processing of the TTI is over, and such frames are not
  received. (issue #317)
- A one-to-many D2D frame now interferes at the D2D transmit power it is sent
  at, not the cellular one.
- A RAC request from a UE the cell no longer serves now gets no response; it
  was granted, and the next RAC scheduling stopped the simulation with a
  `std::out_of_range` error.
- A D2D mode switch no longer leaves uplink H-ARQ processes waiting for feedback
  forever.
- The 32769th multicast address of a network got the destination id 0, which
  means "no node"; it is now an error. (part of issue #347)
- Smaller ones: the Binder's inspector showed the multicast destination id
  counter as negative. And some that changed no result: LteMaxCi treated the
  first background UE as a real one; a background UE's allocation map was keyed
  by the loop index instead of the band; four schedulers erased from the
  connection set they were iterating; the Binder gave an unknown carrier
  numerology 0.

### Upgrading from 1.8.x

An ini file or a network written for 1.8.x needs the changes below.

#### Configuration changes

A custom network needs `radioMedium: CellularRadioMedium` with
`radioMedium.numCarriers = carrierAggregation.numComponentCarriers`, and must
drop `channelControl` (`LteChannelControl` and `ChannelControl` are deleted).

OMNeT++ ignores ini keys that match no parameter, so a moved key that is not
updated is ignored and the run uses the default; OMNeT++ 6.5 reports such
entries as having had no effect, 6.4 does not. Keys written as `**.name`
usually keep matching; keys with a full path do not. `**.channelModel[*].name`
and `**.channelModelType` used to reach a gNB's models and now reach only the
LTE ones: an NR cell's are `radioMedium.nrChannelModel[k]`.

The channel model's `scenario`, `nodebHeight`, `ueHeight`, `buildingHeight`
and `streetWidth`, and the UE's `hysteresisFactor`, are still declared and
stop the simulation with an error when set, so that `**.scenario = ...` in an
old ini file is not ignored.

Below, `radio` stands for `cellularNic.radio`, and for a UE's NR leg
`cellularNic.nrRadio`: on an NR UE, `cellularNic.radio.*` configures the
unused LTE radio and silently changes nothing.

**To the radio medium,** one model per carrier and RAT for the whole network:
per-node channel model settings can no longer be expressed.

- NIC `channelModelType` / `nrChannelModelType` ->
  `radioMedium.channelModelType` / `nrChannelModelType`.
- `cellularNic.channelModel[k].*` -> `radioMedium.channelModel[k].*` (LTE) /
  `radioMedium.nrChannelModel[k].*` (NR).
- `channelControl.pMax`, `sat`, `alpha`, `carrierFrequency` ->
  `radioMedium.pMax`, `sat`, `alpha`, `carrierFrequency` (the beacons' range).

**To the PHY.**

- PHY `channelModelModule` -> PHY `componentCarrierModules` (space-separated,
  primary first; `nrPhy` on an NR leg).
- NIC `cellularNic.channelModel[k].componentCarrierModule`,
  `nrChannelModel[k].componentCarrierModule` -> PHY `componentCarrierModules`
  (the old key is silently ignored and the leg stays on carrier 0).
- NIC `numCarriers`, `numNrCarriers` as the number of a node's carriers -> PHY
  `componentCarrierModules` lists them; a leg with the default serves carrier
  0 only. `numNrCarriers` and a UE's `numCarriers` are gone. A base station's
  `numCarriers` stays: it sizes `bgTrafficGenerator[]`, one per carrier, so it
  must equal its number of carriers.
- channel model `cellInfoModule` -> PHY `cellInfoModule`.

**To the antenna,** `cellularNic.antenna`.

- PHY `txDirection`, `txAngle` -> `cellularNic.antenna.txDirection`,
  `cellularNic.antenna.txAngle`.
- channel model `antennaGainUe`, `antennGainEnB` -> `cellularNic.antenna.gain`
  (UE default 0 dBi, base station 18 dBi).
- channel model `nodebHeight`, `ueHeight` -> the height of each node's
  antenna: `cellularNic.antenna.mobility.offsetZ` above the node's position
  (base station default 25 m, UE 1.5 m; `radio.antenna.mobility.offsetZ` on a
  background or external cell). Setting the old parameters is an error.

**To the radio's receiver,** `radio.receiver`.

- channel model `ueNoiseFigure`, `bsNoiseFigure` ->
  `radio.receiver.noiseFigure` (UE default 7 dB, base station 5 dB).
- channel model `cableLoss` -> `radio.receiver.cableLoss` (default 2 dB).
- channel model `harqReduction` -> `radio.receiver.errorModel.harqReduction`.
- `IdealChannelModel` `per`, `perDl`, `perUl`, `perD2D`, `harqReduction` ->
  the receivers' error model:
  `**.receiver.errorModel.typename = "ConfiguredRateErrorModel"`, and then
  `**.perDl` etc. match its parameters. Same names and default values, but a
  rate is now one per receiver, not per carrier and RAT (see "Ideal channel"
  below).

**To the node.**

- channel model `scenario`, `buildingHeight`, `streetWidth` -> the base
  station node: `*.gnb.scenario` etc. (also on `BackgroundCell` and `ExtCell`
  nodes), same values; `*.gnb*.scenario = ...` sets every gNB. `**.scenario`
  also reaches the channel models' removed parameter and is an error.
  `buildingHeight` now defaults to what the studies give for the scenario (5 m
  rural, 10 m suburban, 20 m urban macrocell) instead of 20 m everywhere.
  Setting the old parameters is an error.
- channel model `insideBuilding` -> the UE node's `insideBuilding`
  (`*.ue[*].insideBuilding`; `**.insideBuilding` still matches). A key with
  the channel model's full path matches nothing and is ignored.

**Renamed, or with a new meaning or unit.**

- UE `hysteresisFactor` (a divisor of the serving cell's beacon SINR) ->
  `hysteresis`, the handover margin in dB (default 3 dB). Setting the old
  parameter is an error.
- carrier `numBands` (also on background and external cells) ->
  `numResourceBlocks`, same meaning: the number of resource blocks. Its
  default is 25 (5 MHz at 15 kHz), was 6. Setting `numBands` is an error.
- base station node `txPower` (read by nothing) ->
  `cellularNic.phy.eNodeBTxPower` (`microTxPower` in a micro cell), as before.
  Setting `txPower` is an error.
- D2D `conflictGraphThreshold`, a number documented as dBm -> the same value as
  a path loss in dB, which is what it is compared with: `90dB`. A bare number
  is an error.
- channel model `correlationDistance` (50 m) -> no default: the shadowing and
  the LOS state take the studies' correlation distances for the link's
  scenario and condition. Set, it replaces both, as before.

**Channel model types.**

- `D2dChannelModel` -> `StochasticChannelModel` (D2D links are evaluated by
  every channel model; `d2dInterference` is now its parameter).

**Background cells.** `BackgroundCell.bgChannelModel.*`
(`BackgroundCellChannelModel`) is removed; a background cell's links are
evaluated by the medium's channel models. Its parameters:

- `antennaGainUe` -> `bgTrafficGenerator.bgUE[*].radio.antenna.gain`.
- `antennGainEnB` -> `bgCell[*].radio.antenna.gain`.
- `ueNoiseFigure` -> `bgUE[*].radio.noiseFigure`.
- `bsNoiseFigure` -> `bgCell[*].radio.noiseFigure`.
- `cableLoss` -> `radio.cableLoss` of the receiving phantom radio.
- `scenario`, `buildingHeight`, `streetWidth` -> `bgCell[*].scenario` etc.
- the heights -> `radio.antenna.mobility.offsetZ` of the cell and of its
  background UEs.
- the fading and LOS keys, `shadowing`, `correlationDistance`, `delayRms`,
  `thermalNoise` and the interference switches ->
  `radioMedium.nrChannelModel[k].*` or `channelModel[k].*`, shared by every
  link on the carrier and RAT (`downlinkInterference` and `uplinkInterference`
  default to off there).
- `insideBuilding`, `antennGainMicro` -> no successor (a phantom radio is
  outdoors).

**Removed.**

- `channelControl.numChannels`.
- `BackgroundScheduler.channelModelModule`.
- channel model `antennGainMicro` (nothing read it).
- channel model `useTorus`, `CellInfo` `constraintArea*` (the toroidal
  playground was not implemented).

**Ideal channel.** `IdealChannelModel` now models only the channel: no
propagation, a fixed large SINR. Whether a frame is received is decided by
the receiver against its error model, as with every channel model. With the
default `BlerCurveErrorModel` an ideal channel loses nothing. This changes
existing configurations without an error: an ini that sets a rate but not the
error model's typename runs without loss, because its keys match nothing, and an
ini with no rate keys goes from 10% loss (`per`'s default) to none. The
lossless default is a fix: the 10% was inherited from `LteDummyChannelModel`,
a configurable packet error source, when it was renamed to `IdealChannelModel`
in 1.7.0, so an "ideal" channel lost 10% of the first transmissions unless
configured otherwise. For a
configured loss rate, set the receivers' error model to
`ConfiguredRateErrorModel`. A direction's rate is read at the end that receives
it, so a loss needs the error model there: a base station reads `perUl`, a UE
`perDl` and `perD2D`. `**.receiver.errorModel.typename` reaches every radio of
a node, so on a dual-connectivity UE an LTE leg still on a stochastic model is
decided at the configured rate too.

#### What can no longer be configured

- **Channel settings per node.** There is one model per carrier and RAT for the
  whole network, so the propagation study, the fading, LOS and shadowing
  settings, the thermal noise and the interference switches are per carrier
  and RAT. One ideal cell in a stochastic network cannot be expressed. Cells
  on different carriers can still differ in these settings, though not in the
  model type, which is one per RAT. (The scenario and the heights are not
  among them: see "The deployment of a link" above.)
- **A background cell's own channel.** Its links use the medium's model of its
  RAT and carrier, with the cell's own scenario and antenna height;
  `insideBuilding` and `antennGainMicro` have no successor.
- **Link budget values per carrier.** Antenna gain, noise figure, cable loss and
  `harqReduction` are per radio, shared by the carriers it serves, and so is a
  configured error rate. These were per carrier and per node; they are now per
  node, also on external and background cells.
- **The building type per UE.** `useBuildingPenetrationHighLossModel` is one
  value per carrier and RAT, so low-loss and high-loss UEs cannot be mixed.

#### What is now an error

These configurations were accepted by 1.8.x but not honored: they ran with
results that did not mean what the configuration said, or crashed. They now
stop the simulation with a message.

- Component carriers of unequal width in one cell (the cell used the width of
  its lowest-frequency carrier on all of them); two component carriers at one
  frequency (with different widths or numerologies, the second cell's UE
  received nothing), or overlapping in frequency (they did not interfere).
- `useTdd` on a carrier of an LTE cell (it changed nothing).
- A UE with handover enabled that hears the beacon of its serving cell, or of
  a cell it could hand over to, on a carrier other than its own primary
  carrier. A UE measures cells on its primary carrier only (inter-frequency
  measurements are not modeled), so it silently never handed over to such a
  cell. A second frequency layer with fixed associations, handover disabled,
  is still valid.
- An external or background cell on a carrier the network does not have (it
  interfered with nobody), or wider than its carrier (it was cut to the
  carrier's bands); fewer background traffic generators on a base station than
  it has carriers (a crash).
- An indoor UE under a study and scenario that define no building
  penetration loss, or one the model does not implement.
- A building height or street width of 0 m (the path loss was -inf or
  infinite, and the SINR NaN), or outside the range the study gives.
- Antenna heights the formulas cannot take: an antenna at or below 1 m in the
  urban scenarios (the breakpoint distance is not positive there), and
  heights outside what the study gives for the scenario. The second check
  follows the "applicability range, antenna height default values" of TR
  36.814 Table B.1.2.1-1, TR 36.873 Table 7.2-1 and TR 38.901 Table 7.4.1-1,
  and is exact where a table gives one value: under TR 38.901 an urban
  macrocell base station is at 25 m and an urban microcell one at 10 m.
  `tolerateHeightViolation` on the channel model switches the second check
  off. The indoor hotspot examples, whose base station was at 25 m, now have
  it at 3 m.
- Cells of one site that stand apart or are in different scenarios (they share
  the LOS state and the shadowing, which presumes one place).
- The removed parameters named under "Configuration changes".

#### Statistics

- `rcvdSinrDl`, `rcvdSinrUl`, `measuredSinrDl` and `measuredSinrUl` are
  recorded by the UE's `radio.receiver` (`nrRadio.receiver` on an NR leg), in
  both directions (the uplink SINR, measured at the base station, is recorded
  per UE), instead of by the channel model. On a radio that serves more than
  one carrier, the plain name is the total and each carrier also gets its own,
  `<name>-<MHz>MHz` (e.g. `rcvdSinrDl-3500MHz`).
- `rcvdSinrD2D` is now recorded by the receiving UE's radio receiver, per UE
  (and per carrier), and exists only on D2D-capable radios.
- A UE's `distance` is the distance between the UE's antenna and its serving
  base station's, the 3D distance the path loss takes; it was the distance
  between the two nodes.

Analysis scripts that read these statistics from the channel model's path
need updating.

### Known limitations

The radio model deviates from the specifications in ways that matter for
some studies. These are the ones a user should know before trusting a result.
We will gradually address these limitations in upcoming releases.

- **The receive chain.** The block error of a transmission is computed per
  resource block, and the blocks' success probabilities are multiplied, so it
  grows with the allocation: wide allocations are penalized. One set of BLER
  curves (LTE, 15 CQIs up to 64QAM, a fading channel) serves LTE and NR, while
  the NR MCS table defaults to the 256QAM one, which gives a CQI a higher rate
  than the curves were made for, so comparisons of LTE against NR at equal SINR
  are not meaningful. The thermal noise is one configured value (by default
  -104.5 dBm, that of the 50 resource blocks of a 10 MHz channel), which does
  not follow the bandwidth or the numerology, and the transmit power is not
  split over the resource blocks: where noise dominates, the SINR is too high
  on wider carriers and too low on narrower ones. A CQI describes the channel
  of the slot it is first used for: it has no measurement delay. Reworking this
  chain is planned for a future release.
- **Fast fading** is drawn independently per resource block, and a link in
  line of sight fades like one that is not (no Rician fading), so
  frequency-selective scheduling gain is overstated and LOS links fade too
  deeply.
- **The antenna pattern** has a fixed beamwidth (65 degrees, 70 under TR
  36.814) and no downtilt.
- **No uplink power control.** Uplink interference between cells is
  therefore much higher than in a network that has it.
- **No MIMO,** as before.
- **One propagation study per carrier and RAT.** An eNB and a gNB of one site
  share the LOS state and the shadowing drawn by whichever of their two channel
  models evaluated the link first, although TR 36.814 and TR 38.901 differ in
  both.
- **A site's sectors are separate base station nodes.** A handover between
  two sectors of a site is modeled as a handover between nodes over X2, and
  the site has one core connection per sector.
- **Device-to-device links** are evaluated with base-station formulas (see
  "The deployment of a link"), and a cable loss on a link that has none.
- **Flat ground** at z = 0 is assumed; there is no terrain.
- **Inter-frequency handover** is not modeled.
- The users guide's statement that the SINR distribution matches the
  RP-180524 calibration has not been re-checked with the new medium.
- Smaller deviations from the studies that the review found are tracked in
  issue #332, among them the shadowing correlation, the redraw of the LOS
  state, the non-monotonic BLER curves, and TR 38.901's single-frequency
  penetration loss in multi-carrier runs.

### For model developers

- `IRadioEndpoint` is the channel models' view of a radio; the channel model
  entry points take the radio the evaluation is at as their first argument.
  A what-if (a CQI, a cell-selection probe) is evaluated on the medium:
  `CellularRadioMedium::computeRsrp()` / `computeSinr()` with a hypothetical
  `CellularTransmission`.
- `IRadioEndpoint` also gives the deployment of a base station's cell
  (`getDeploymentScenario()`, `getBuildingHeight()`, `getStreetWidth()`) and
  the end of the channel a radio is at (`getChannelEndId()`: the UE node, or
  the site), by which the medium keeps the LOS state and the shadowing
  (`ChannelEndsKey`; `getLosMap()` and `getShadowingMap()` take no carrier).
- The path loss formulas (`PathLossModel` and its three studies) now take the
  deployment of the link with each call (`PathLossModel::Deployment`, with the
  clutter of an InF cell), and `checkHeights()` rejects heights they cannot
  take. They also give the link's correlation distances.
- A base station's deployment and site, and a UE's `insideBuilding`, are now
  parameters of the node (the deployment and `insideBuilding` were the
  channel model's; `site` is new); the PHY reads them. A phantom radio joins
  the medium with `addCellToMedium()` or `addUeToMedium()`.
- `PhyPisaData::getBler()` now takes the SINR as a double (it took an int),
  and `PhyPisaData::isBelowCurves()` says where no CQI can carry a block. The
  scheduler's band limits -1 and -2 are `BandLimit::NO_LIMIT` and
  `BandLimit::EXCLUDED`.
  `ChannelModelBase::computePathLoss(distance, dbp, los)` became
  `computeUeToUePathLoss(cellId, a, b, los)`.
- `CellularAntenna` is a compound module with an optional `mobility`
  submodule, as INET's antennas (`AntennaMobility` by default).
- The receiver's error model is a module interface, `ICellularErrorModel`
  (`BlerCurveErrorModel`, `ConfiguredRateErrorModel`).
- Deleted: `LteChannelControl`, `ChannelControl`, `D2dChannelModel`,
  `Tr38901D2dChannelModel`, `ID2dChannelModel`, `BackgroundCellChannelModel`,
  `getSINR_bgUe()`, `getRSRP(frame)`, the Binder's uplink transmission map,
  `LteMacEnb::getDl(Prev)BandStatus()`, `UserControlInfo::coord` (the sender's
  position is `AirFrame::startPosition`, stamped by the radio),
  `TrafficGeneratorBase::getCoord()`,
  `LteAllocationModule::getAllocatedBlocks()`, the Binder's lists of external
  cells and background schedulers, `IBackgroundTrafficManager::getBsTxPower()`
  / `getBsCoord()`, and the position and power arguments of `computeCqi()`. A
  custom generator's `getTxPwr()` override has no effect any more: the power
  is its radio's.
- A custom channel model, PHY, background generator or network written against
  the previous API needs porting; research forks with their own channel model
  are affected the most.

## v1.8.2 (2026-12-08)

This is a bug fix release. Only one fix changes simulation results: a fix in the
RAC procedure lowers the uplink delays of UEs, mainly NR ones, with a certain
traffic pattern. The other fixes are for simulations that aborted or could not
start: handover between cells that have no X2 link, the QoS-aware scheduler at a
cell with no UEs, the emulation examples, and several errors that did not name
their cause.

This release requires INET-4.7.0 and OMNeT++ 6.4.0 or 6.5.0 (unchanged from v1.8.1).

### MAC

- **Uplink data waited for the response window of a request already served
  (issue #319).** After a RAC request, a UE sent no other one for
  `raResponseWindow` slots (3 in LTE, 20 in NR), even when the grants that
  answered the request had already taken all its data. Data that arrived after
  that waited for the rest of the window. This affected NR UEs whose uplink
  traffic has gaps between its packets: VoIP, periodic and request-response
  traffic. For example, an NR UE that sends a 100-byte datagram every 20 ms could
  request resources only every 22 or 23 slots, so the delay of its datagrams grew
  from 8 ms to 24 ms, datagram by datagram. The window now ends when the UE has
  sent all its data, which is where TS 36.321 and TS 38.321 (5.4.4) cancel the
  pending scheduling request. With data left, the window runs as before. In LTE
  the window is shorter than the time the response takes, so only a few LTE
  configurations change.

- **`QOS_PF` at a base station with no UEs (issue #320).** The QoS-aware
  scheduler aborted the run with "QoSAwareScheduler requires DRB QoS profiles but
  none were configured" at any base station that had no UE with a QoS-profiled
  bearer attached at its first scheduling period: a cell with no UEs next to a
  populated one, or a cell that UEs only hand over to. It now runs. A bearer
  without a QoS profile is scheduled with the neutral weight, as before, and a
  `QOS_PF` configuration where no bearer has a QoS profile schedules as plain
  proportional fair.

- **A UE that left its cell with an uplink grant pending (issue #322).** A
  simulation with handover, or with a UE that can lose its cell, could abort,
  depending on timing, with "check_and_cast(): Cannot cast nullptr to type
  'simu5g::LteMacBase*'" in the UE's MAC. This was seen on the NR leg of a dual
  connectivity UE whose master cell handed over. The UE now discards its grants
  when it leaves its cell.

- **`pilotMode = "MIN_CQI"`.** The mode could not be selected: the parameter
  accepted only the misspelled `"IN_CQI"`, which then failed at initialization
  with "Unknown Pilot Mode IN_CQI".

### Handover and X2

- **Handover only to a cell the serving cell has an X2 link to.** An attached UE
  took the cell with the strongest beacon as its handover target, even if the
  serving cell had no X2 link to it. The handover is carried over X2, so it could
  not complete, and the simulation aborted later in UDP with "Address contains no
  value" or "send: unspecified destination address". Networks whose cells are X2
  chains, such as `nr/mec/multiOperator`, can reach this. Such a cell is now not
  taken as the target. This is a limitation of the model: a real network would
  hand over through the core network (S1-based handover in LTE, N2-based in NR),
  which Simu5G does not model.

- **Clear errors for X2 misconfigurations.** Sending to a base station that is no
  X2 peer of the sender, for example a dual connectivity master with no X2 link
  to its secondary, is now an error that names the two base stations. More X2
  clients connecting to a base station than it has X2 apps (`numX2Apps`) is an
  error too; it aborted with a failed assertion in `std::list`.

- **Handover with serialized packets (issue #318).** A simulation that
  serializes its packets (emulation, computed checksums, PCAP recording) aborted
  at the first datagram a base station forwarded to the target of a handover,
  because `X2HandoverDataMsg` had no serializer. `X2DualConnectivityDataMsg`
  still has none.

### Core network and MEC

- **Undeliverable GTP-U packets (issue #292).** When a GTP-U packet could not be
  delivered, for example because the routes of the core network did not lead to
  the tunnel peer, the simulation aborted with "check_and_cast(): Cannot cast
  (inet::Indication*) ERROR to type 'inet::Packet*'". The run still stops, but
  the message now says that the packet did not reach its tunnel peer, and gives
  the ICMP type and code.

- **`MultiUeMecApp` (issue #296).** A MEC app derived from `MultiUeMecApp` stopped
  at initialization with an unknown parameter error for `vimModule`. The NED type
  now extends `MecAppBase`, like the other MEC apps.

- **More than 2048 NR UEs.** NR UEs get the node ids 2049, 2050, ... and the ids
  of background UEs start at 4097. The 2049th NR UE of a network was silently
  treated as a background UE by the channel model and by the `MAXCI` scheduler.
  Such an id is now an error.

### Examples

- **The emulation examples start again.** None of the six networks under
  `emulation/` had the `coreControl` module that the base stations need since
  v1.8.0, so each stopped during initialization with "Module not found on path
  'coreControl'".

- **`emulation/mec/extUeAppMecApp`** ran on a carrier with 6 resource blocks
  instead of the 10 its ini file asks for, because of misspelled parameter names.

- **`lte/cars` and `nr/cars`** ran without the dynamic cell association they ask
  for. Their ini files set `dynamicCellAssociation` on the PHY, where an earlier
  release had it; the parameter is in `rrc.connectionControl` and
  `rrc.nrConnectionControl`.

- **Documentation.** The NR tutorial and the NR standalone showcase pages show
  their network again.

### Validation

The fixes come with new module tests: `PeriodicUlRequest_OneGrant`,
`PeriodicUlRequest_TwoGrants`, `QosSchedulerCellWithoutUes`,
`GtpTunnelRejected_PeerPortMismatch`, `NodeIdRejected_BackgroundUeRange` and
`X2Rejected_MoreClientsThanServers`, and the unit tests `BinderX2PeerAddress`
and `X2HandoverDataMsgSerializer`.

Bugs fixed in this release: https://github.com/Unipisa/Simu5G/issues?q=is%3Aissue+milestone%3Av1.8.2


## v1.8.1 (2026-11-10)

A bug fix release. Several of the fixes affect simulation results, mainly
in NR scenarios under heavy traffic, where data that was previously lost is
now delivered and downlink delays are lower. Results recorded with v1.8.0
may therefore differ from those of this release; the items below describe
which configurations are affected. Most of the bugs fixed in this release
were reported by Mohamed Seliem (University College Cork), each with the
faulty code pinpointed.

This release requires INET-4.7.0 and OMNeT++ 6.4.0 or 6.5.0 (unchanged from v1.8.0).

### MAC

- **No more silent data loss when the H-ARQ processes run out (issue #310).**
  Under sustained traffic the MAC requested data from RLC and then deleted the
  MAC PDU if no H-ARQ process was free, and no statistic recorded the loss. In
  the scenario of the issue (1400 bytes every 0.25 ms in both directions on a
  gNB's and a UE's default five processes) about 19% of the frames were lost in
  each direction. The data now stays in RLC until a process frees up. The
  downlink scheduler no longer grants a UE whose processes are all busy, and a UE
  leaves unused an uplink grant it has no free process for. A MAC PDU that finds
  no free process is now an error, not a silent loss. D2D is the exception: a
  D2D PDU can still be deleted, with a warning in the log, which the
  `MultiplePairs-*-D2D-wReuse` configurations reach.

- **Unused uplink grants are a simplification.** In a real system the gNB names
  the H-ARQ process in the uplink grant, so it never issues a grant that the UE
  has no process for. Here the grant's resource blocks go unused, and the UE's
  data waits.

- **Fewer than the default H-ARQ processes on LTE.** With `harqProcesses` at 5 or
  fewer, an eNodeB lost data the same way, and an LTE UE aborted the simulation
  with "H-ARQ TX buffer: new process selected for tx is not completely empty". No
  run with the default of 8 reached either.

- **Delayed NR downlink data (issue #311).** A downlink grant could fall a few
  bytes short of the RLC headers of the queued SDUs. The end of an SDU then stayed
  in the buffer with the connection marked inactive, and waited for the next SDU to
  arrive. This inflated delays by up to a whole packet interval (`CBR-DL` in
  `standalone_multicell`, a frame every 20 ms: mean `cbrFrameDelay` 24.9 ms before,
  4.9 ms now), and could lose the last frame of a burst. A connection marked
  inactive with data in its buffer is now an error.

- **Schedulers that cap grants, such as DRR (issue #311).** A capped grant could
  mark a connection as finished while it still had data, so its frames were
  delayed until new data arrived, or never sent.

- **NR uplink scheduler.** The gNB no longer spends resource blocks on grants for
  a UE whose H-ARQ processes are all busy. No data was lost here; this needs a
  `harqFbEvaluationTimer` larger than the default to show.

### RLC and GTP-U

- **`rlcDelayDl` and `rlcDelayUl` count from the SDU's arrival at RLC (issue
  #309).** They measured from the creation of the packet, and so could include
  time spent on other nodes, links and queues. For example, in `lte/d2d`
  `MultiplePairs-UDP-Infra` they counted the whole uplink leg of UE-to-UE traffic
  delivered locally at the eNB (13.5 ms before, 5 ms now).

- **INET flow measurements across the 5G system (issue #309).** A
  `FlowMeasurementRecorder` behind a UE recorded nothing for a flow marked on the
  data network, because `GtpUser` lost the flow's region tags at each tunnel
  endpoint. `GtpUser` now keeps the packet and only adds or removes the GTP-U
  header. As a result, a packet now keeps its identity and creation time across
  the tunnel.

### Build

- **macOS.** The `receiveSignal()` overrides of `CoreControl`, `D2dBinder` and the
  `D2dAmc` mixin take `intval_t`. Declared with `long`, they did not compile on
  macOS.

### Validation

The fixes come with new module tests: `SaturatedNrTrafficNoMacLoss`,
`FewHarqProcessesLteDlNoMacLoss`, `FewHarqProcessesLteUlNoMacLoss`,
`SlowHarqFeedbackNrUlGrants`, `DlCappedGrantKeepsBacklog`,
`DlGrantCoversEverySduHeader` and `EthernetSessionFlowMeasurement`.

Bugs fixed in this release: https://github.com/Unipisa/Simu5G/milestone/1?closed=1


## v1.8.0 (2026-10-07)

The most significant change in this release is the support for new PDU
session types: besides IPv4, a UE can now have an IPv6, IPv4v6, Ethernet or
Unstructured session, carried end to end from the UE to the data network.
The control plane was rebuilt after 3GPP's division of responsibilities,
with a core network control module and control-plane entry points in the
base stations, UEs and user plane nodes. GTP-U tunnels now carry
per-session TEIDs and, in a 5G core, the QFI. Header compression is
modeled as ROHC configured per bearer. This release, like all releases
since v1.3.1, was developed by Andras Varga and the OMNeT++ core team.

This release requires INET-4.7.0 and OMNeT++ 6.4.0.

### Session types: the UE's sessionType parameter

The session type is the UE's request, as in 3GPP: the PDU session type of
the PDU Session Establishment Request in a 5G core, or the PDN type in an
EPC. The new `LteUe` parameter `sessionType` takes `"IPv4"` (the default),
`"IPv6"`, `"IPv4v6"`, `"Ethernet"` or `"Unstructured"`. The request travels
with the UE's attach to `CoreControl`, which establishes the session with
that type. Every node that ends one of the session's tunnels keeps the type,
so the user plane dispatches on the type instead of parsing packets. An EPC
(a `PgwStandard` anchor) carries the IP types only, and a non-IP session
anchored at a PGW is an error.

**One session per UE.** In 3GPP a UE may have several PDU sessions at once, e.g.
an IPv4 session to the Internet and an Ethernet session to an industrial LAN,
each with its own type, anchor and bearers. In Simu5G a UE has exactly one,
whose type is selected by its `sessionType` parameter. This is a deliberate
simplification that keeps configuration simple: one parameter per UE, and no
session reference in the bearer definitions. Future releases may lift this
limitation and offer an alternative configurator that allows multiple sessions
per UE at the cost of requiring more complex configuration.

Bearers are typed by the session of their UE, so the bearer definitions no
longer carry a type. The `pduSessionType` and `upperProtocol` fields of
`staticDrbs`, `onDemandDrbs` and `drbProfiles` are gone. A definition that
still has one is an error that names the UE parameter. In v1.7.0 only the
default `"IPv4"` worked, so in practice the fields can simply be deleted.

The UE passes the session type to its NIC as well, so the `cellularNic` of
`LteUe` is now typed by the new `IUeCellularNic` interface: an `ICellularNic`
with a `sessionType` parameter. The built-in UE NICs implement it; a custom UE
NIC must implement it too.

### IPv6 and IPv4v6 sessions

- The user plane is address-family neutral. The `Binder` maps `L3Address`es
  to node ids. A UE's addresses are registered by the UE RRC's `Registration`
  submodule, which follows the cellular interface's configuration as it
  changes during the run: link-local and autoconfigured IPv6 addresses
  appear only after initialization. On an IPv4v6 session, IPv4 and IPv6
  datagrams share the session's bearers, and each goes up as its own
  protocol.

- **Neighbor Discovery at the anchor**: in a 5G core, the IP link of an IPv6
  session runs between the UE and its anchor UPF (TS 23.502). The new
  `Ipv6NdResponder` module, present in `Upf` and `PgwStandard` when
  `hasNdResponder = true` (default false), answers the UE's Router
  Solicitations with a Router Advertisement that makes it the UE's default
  router (`fe80::1` by default). It also answers reachability probes and
  consumes duplicate address detection. A UPF without a responder throws when
  a UE's link-local IPv6 traffic arrives, instead of leaking it onto the
  data network.

- QFI rule filter expressions are evaluated on every packet of their site.
  For an IPv6 UE this includes its Neighbor Discovery traffic, so the
  examples in the `BearerConfigurator` and `QfiRuleSet` documentation now
  guard their expressions with `has(udp)`. For `dscpAsQfi` rules, the DSCP is
  also read from the IPv6 Traffic Class field.

- D2D groupcast remains IPv4-only. An IPv6 multicast packet of a D2D-capable
  UE goes up the session like that of any other UE.

- Examples: `VoIP-DL-IPv6`, `VoIP-UL-IPv6`, `VoIP-DL-IPv6-Rohc`,
  `VoIP-DL-IPv4v6` and `VoIP-UL-IPv4v6` in `nr/standalone`;
  `VoIP-DL-MultiQfi-IPv6` and `VoIP-UL-FilterRules-IPv6` in
  `nr/standalone_drb`; `CBR-DL-IPv6` in `nr/standalone_multicell`, which
  includes handovers; `NeDualConn-VoIP-DL-IPv6` in `nr/dualConnectivity`; and
  `SinglePair-UDP-D2D-IPv6` in `lte/d2d`. In these examples the UEs, the
  server and the router are IPv6-only, while the transport network (N3, S1-U,
  X2) stays IPv4.

### Ethernet sessions

A UE whose `sessionType` is `"Ethernet"` (TS 23.501 5.6.10.2) gets the link
layer of an INET Ethernet node, with the cellular NIC as one of its Ethernet
ports. The UPF switches the session's frames in an Ethernet bridge, among
its Ethernet sessions and its N6 Ethernet LAN.

- **UE**: the new `ethernetMode` parameter selects what the UE is on that
  link layer. With `"host"` (the default), the UE is an Ethernet host whose
  raw Ethernet applications (e.g. INET's `EthernetSourceApp` and
  `EthernetSinkApp`) use the NIC's MAC address. With `"bridge"`, the UE
  bridges between the cellular NIC and its `eth[]` interfaces, behind which
  further devices can be connected. The 5GS does not carry the FCS: it is
  removed on entry and rebuilt on exit.

- **QoS rules** classify a frame by its headers. Their filter expressions
  can read the Ethernet MAC header and the 802.1Q C-TAG and S-TAG (PCP, DEI,
  VID); a module test documents the accessible fields. A `dscpAsQfi` rule
  does not match a frame, and a `dscpAsQfi` rule scoped to an Ethernet UE is
  an error.

- **UPF**: the new `EthernetSessionBridge` (submodule `ethBridge`, present
  with `hasEthernetBridge = true`) is built on INET's `BridgingLayer`. It
  has one port per session, which is created when the session is
  established and removed, along with its learned addresses, when the
  session is released. Its N6 port is the UPF's `dnEth` interface, which is
  connected to the `dnEthg` gate; being the bridge's port, `dnEth` is not an
  interface of the UPF's network layer. Traffic between two UEs is switched
  at the UPF without passing through N6.

- **Not modeled** (listed in `EthernetSessionBridge`'s documentation):
  VLAN-scoped flooding, ARP/ND proxying, allowed VLAN and MAC lists, S-TAG
  and C-TAG handling, reporting learned MAC addresses to the SMF, PSA
  relocation, and 5G VN groups. IP over an Ethernet session is not
  configured automatically.

- **Restrictions**, each an error: an Ethernet session needs a 5G core and an
  anchor UPF with an Ethernet bridge, and it is not supported on a
  D2D-capable UE or together with ROHC.

- Examples: `simulations/nr/ethernet`, with configs `Ethernet-Hosts`,
  `Ethernet-Bridge` (VLAN 42 frames, with PCP 5 mapped to a second QoS flow
  and DRB), `Ethernet-Handover` and `Ethernet-Mixed` (Ethernet, IPv4 and
  Unstructured UEs at one UPF).

### Unstructured sessions

A UE whose `sessionType` is `"Unstructured"` (TS 23.501 5.6.10.3) sends
opaque payload. The anchor UPF carries it to an application server over the
session's N6 point-to-point tunnel, in UDP/IP datagrams (TS 29.561 9.2).

- **UE**: the new `UnstructuredApp` (and its send-only and receive-only
  variants, `UnstructuredSourceApp` and `UnstructuredSinkApp`) attaches to the
  cellular NIC directly, as no network layer is involved. A UE has at most
  one, in the new `unstructuredApp[]` submodule vector
  (`numUnstructuredApps`, default 0).

- **UPF**: the N6 side is configured on the UPF's `nodeControl` module with
  the `unstructuredPrefix`, `unstructuredServer`, `unstructuredServerPort`
  and `unstructuredPort` parameters. TS 29.561 defines no UDP port for the
  tunnel, so the two port parameters have no default. `CoreControl` allocates
  an N6 address to each session from the prefix.

- **Restrictions**, each an error: an Unstructured session needs a 5G core
  and a UE stack with SDAP, and it has a single QoS flow on the default
  bearer. A second bearer, a QoS rule scoped to the UE, reflective QoS, ROHC
  and a D2D-capable UE are rejected. MEC steering does not apply, as it goes
  by the IP destination.

- Examples: `simulations/nr/unstructured`, with configs `Unstructured`
  (with an IPv6 data network, the variant TS 29.561 describes),
  `Unstructured-Ipv4N6`, `Unstructured-Handover` and `Unstructured-Mixed`.

### Control plane: CoreControl and the nodes' control-plane entry points

The configuration and signaling that v1.7.0 performed from the
`BearerConfigurator`, the `Binder` and the UE now run between modules that
correspond to the 3GPP entities, as calls named after the messages they
stand for:

- **`CoreControl`** is a new network-level module, next to the `Binder` and
  the `BearerConfigurator`. It is the MME and the gateways' control plane of
  an EPC, or the AMF and SMF of a 5G core. It establishes and releases the
  UEs' sessions and programs the nodes that end their tunnels. It also
  delivers the authored QFI rules to their evaluation sites.

- **`ConnectionControlEnb`** is the base station's entry point (submodule
  `rrc.connectionControl`). It owns the node's TEID space and its UEs' DRB
  identities, establishes their bearers, and runs the network side of
  attach, handover and radio link failure. Its D2D variant,
  `ConnectionControlEnbD2D`, also establishes the sidelink and multicast
  bearers.

- **`ConnectionControlUe`** is the UE's entry point. It is the former
  `HandoverController`, which is renamed because it now does more than
  handovers: measurements and reports, the execution of a commanded
  handover, and attachment and detachment.

- **`UserPlaneNodeControl`** (submodule `nodeControl` of `Upf` and
  `PgwStandard`, and so of the MEC host's UPF) is a user plane node's entry
  point, the end of N4/S11 at which its sessions are established, modified
  and deleted.

- The **`BearerConfigurator`** is now read-only: it holds the bearer
  definitions and the QoS rule tables, which are read by the base stations
  and by `CoreControl`. The bearer definition schema is unchanged, apart
  from the removed `pduSessionType`/`upperProtocol` fields and the new
  `rohc` field.

- **Attach**: a UE leg requests an RRC connection from its serving base
  station, which registers the UE with the core network (INITIAL UE
  MESSAGE). The core network establishes the session and asks the base
  station to set up the session's resources: the tunnels, the UE's uplink
  QoS rules, and its static bearers. As a consequence, static bearers are
  now established UE by UE rather than table entry by table entry. In
  networks where several UEs have several static bearers each, this changes
  module ids and the order in which results are recorded, but not their
  values.

- **Handover**: the UE leg sends its serving base station a
  MeasurementReport with the serving and the best cell. The base station
  decides through `selectHandoverTarget()`, an overridable policy hook whose
  default takes the reported cell, so handovers happen where and when they
  did before. The source and the target prepare the handover over Xn
  (HANDOVER REQUEST/ACKNOWLEDGE), carrying the leg's context, including its
  bearer configuration. The source then commands the UE. When the UE
  arrives, the target asks the core network to switch the path (PATH SWITCH
  REQUEST) and releases the source (UE CONTEXT RELEASE). The two X2 control
  messages that announced a handover and stopped the forwarding are no
  longer sent, so the X2 transport's results (SCTP, PPP) change in every
  network with handovers.

- **Radio link failure**: the node that detects it informs the peer through
  the peer's control-plane entry point, instead of reaching into the peer's
  `BearerManagement`.

The signaling is modeled as direct calls: no RRC, NAS, S1AP/NGAP or PFCP
messages are transmitted, a procedure takes no time, and procedures have no
explicit state machines, timers or failure cases.

Networks and configurations written for v1.7.0 need these updates:

- **Declare `CoreControl`**: every network with base stations needs a
  `coreControl: CoreControl` submodule next to `binder` and
  `bearerConfigurator`. The base stations require it, and initialization
  fails without it.

- **Renamed modules**: `HandoverController` is now `ConnectionControlUe`,
  `HandoverControllerD2D` is now `ConnectionControlUeD2D`, and
  `IHandoverController` is replaced by `IConnectionControl`. In the `Rrc`
  compound, `handoverController` and `nrHandoverController` are now
  `connectionControl` and `nrConnectionControl`, and their conditions
  `hasHandoverController` and `hasNrHandoverController` are now
  `hasConnectionControl` and `hasNrConnectionControl`. Ini keys of the form
  `**.rrc.handoverController.<param>` must be updated accordingly.

- **Renamed and removed parameters**: `PhyUe`'s `handoverControllerModule`
  and `otherHandoverControllerModule` are now `connectionControlModule` and
  `otherConnectionControlModule`. The `bearerConfiguratorModule` parameter of
  `BearerManagement`, `Ip2Nic`, `NrSdap` and `Registration` is replaced by
  `connectionControlModule`, and `TrafficFlowFilter` no longer has one. Also
  removed are `GtpUser`'s `ipOutInterface` and `interfaceTableModule`,
  `DcMux`'s `binderModule`, `HandoverPacketHolderEnb`'s
  `handoverX2ForwarderModule` and `HandoverX2Forwarder`'s
  `handoverPacketHolderModule`. All of these have defaults, so only
  configurations that override them are affected.

- **C++ API**: the X2 handover control message (`X2HandoverControlMsg`,
  `X2HandoverCommandIE`) and the `LteProtocol::ipv4uu` dispatch label are
  gone, the `Binder`'s address maps take `L3Address`, and the `Binder` no
  longer keeps handover state.

### GTP-U: session tunnels with TEIDs, PDU Session Container, End Marker

In v1.7.0 every GTP-U tunnel carried TEID 0, and each node found the UE of a
datagram from its inner IP address. Now:

- Each UE has a session (session ID 1), anchored at the UPF or PGW where it
  was established, for its whole lifetime (SSC mode 1). Each tunnel's TEID
  is allocated by its receiving end. Base stations and UPFs identify the
  session from the TEID, which also works for non-IP sessions and for IPv6
  packets with the unspecified source address.

- The GTP-U header follows TS 29.281. The N3 tunnels of a 5G core carry a
  PDU Session Container extension header (TS 38.415) with the QFI, which
  makes the header 16 bytes instead of 8. **This changes the results of
  every network with N3 traffic towards a UPF.** The header is serialized in
  the real format, so the QFI is visible in PCAP recordings and survives
  emulation.

- Downlink forwarded over X2 during a handover travels on the target's TEID.
  Dual connectivity bearers have per-bearer X2-U tunnels with their own
  TEIDs, so PDCP PDUs relayed between the master and the secondary no longer
  carry simulation-only metadata across X2.

- At the path switch, the anchor ends the old downlink path with a GTP-U End
  Marker (TS 29.281 7.3.2). The source relays it after the downlink it
  forwards, and the target holds back the downlink of the new path until the
  End Marker arrives (TS 23.502 4.9.1.2.2). Downlink is therefore no longer
  reordered at a handover. **This changes the results of every network with
  handovers.**

- The base station's user plane is wired directly, as in 3GPP: the cellular
  NIC connects to the base station's user plane relay (see below), not to
  the base station's own IP layer. Traffic between two UEs of the same base
  station is handed straight back to the NIC.

### Header compression (ROHC) configured per bearer

In v1.7.0, header compression was a per-node parameter,
`headerCompressedSize`, which enabled compression on every bearer of the
node and also set the compressed size. In 3GPP it is a per-DRB setting
(TS 38.331 PDCP-Config), normally used only on voice bearers.

- Bearer definitions (`staticDrbs`, `onDemandDrbs`, `drbProfiles`) have a new
  `rohc` field: `true` (every modeled profile), `false` (the default), or
  `{profiles: [...]}`, which restricts compression to some of the profiles
  `"rtp"`, `"udp"`, `"tcp"` and `"ip"`. Each packet is compressed with the
  most specific configured profile that fits it, and a packet that no
  profile fits is sent uncompressed. IPv6 datagrams are supported.

- **Unidirectional mode (U-mode, RFC 3095)**: each flow has a context. A
  bearer has up to 16 contexts (CIDs 0..15), and when they are all taken,
  the least recently used one is taken over. A context starts in the IR
  state, moves to FO and then to SO, and is periodically refreshed. Header
  sizes and transition counts are parameters of the PDCP TX entity
  (`rohcSoHeaderSizes`, `rohcFoHeaderSizes`, `rohcIrOverhead`,
  `rohcIrPackets`, `rohcFoPackets`, `rohcIrRefresh`, `rohcFoRefresh`), with
  defaults taken from the open-source ROHC library. Contexts restart at a
  handover. Context damage after losses, O-mode and R-mode, and ROHCv2 are
  not modeled.

- **On by default for voice**: the new `BearerConfigurator` parameter
  `rohcForDrbProfiles` names the QoS profiles that get ROHC when their
  definition does not state `rohc`. Its default, `["5qi-1", "qci-1"]`, turns
  compression on for bearers whose definition names the conversational
  voice profile. **This changes results for such configurations.** In the
  `VoIP-UL-CrossLcg` example, for instance, the mean frame delay drops from
  19.46 to 17.54 ms. Bearers that carry voice without naming one of these
  profiles are not affected. To restore the previous behavior, set
  `rohc: false` on the definition or `rohcForDrbProfiles = []`.

- ROHC applies to IP sessions only. On other session types the policy is
  skipped, and an explicitly stated `rohc` is an error.

- **Migration**: setting `headerCompressedSize` is now an error. Use the
  `rohc` field instead, and set `rohcSoHeaderSizes` if you need a specific
  steady-state size. Unlike v1.7.0, each flow's first packets now carry the
  larger IR and FO headers. The unused `LteRohcPdu` message class is
  removed; the compressed header is represented by `RohcHeader`.

### The UE is an INET StandardHost

`LteUe`, and with it `NrUe`, `LteCar` and `NrCar`, now extends INET's
`StandardHost`, with the cellular NIC as one more network interface of the
link layer, next to `lo` and the `eth[]` interfaces. The UE used to repeat the
structure of INET's node base modules by hand; it now inherits it, together
with `StandardHost`'s configuration options, and `StandardHost`'s optional
submodules (e.g. `clock`) become available in the UE.
Simulated traffic is unchanged: in the fingerprints, `tplx` and `~tNl` are
identical, while `tilx` (module ids) and `sz` (the scalars of the removed
`encap` module) change.

Configurations written for v1.7.0 may need these updates:

- **IP forwarding**: `*.ue.ipv4.forwarding = true` must become
  `*.ue.forwarding = true`. `StandardHost` sets its network layers'
  `forwarding` from its own parameter, so the old key is silently ignored
  rather than rejected. The emulation examples are updated.

- **Radio input gate**: the UE's `radioIn` gate is renamed `lteRadioIn`,
  because `StandardHost` already has a `radioIn[]` gate vector (for its
  wireless LAN interfaces). The gate receives the air frames by direct
  sending and is not connected in networks, so only code that refers to it
  by name is affected.

- **`encap` renamed `ethernet`**: the Ethernet encapsulation of the `eth[]`
  interfaces (emulation mode) is now `StandardHost`'s `ethernet` submodule,
  and it exists only when the UE has `eth[]` interfaces. Parameter settings on
  `ue.encap` must address `ue.ethernet` instead.

- **`ethg[]` gates**: the UE now has `ethg[]` gates for its `eth[]`
  interfaces, as every INET node does. A network containing a UE with
  `eth[]` interfaces whose `ethg[]` gates stay unconnected (e.g. emulation)
  must declare `connections allowunconnected`, as INET requires for
  `StandardHost`; all emulation examples already do.

- **Interface order and name resolution**: the UE's interfaces are now
  registered as `lo0`, the `eth[]` interfaces, then `cellular` (previously
  `cellular` came before the `eth[]` interfaces). An address given as the
  UE's name, e.g. `destAddress = "ue[0]"`, resolves to the first
  non-loopback interface that has an address; for a UE whose `eth[]`
  interfaces have IP addresses (emulation), that is now an `eth[]` address,
  which the core network cannot deliver to, and the traffic is lost without
  an error. Name the cellular interface explicitly in such configurations:
  `"ue[0]%cellular"`. UEs without addressed `eth[]` interfaces, which
  includes all simulation examples, are unaffected.

### The user plane relay

The nodes that end GTP-U tunnels (`eNodeB`, `gNodeB`, `Upf` and
`PgwStandard`) now have a `relay` submodule, a `UserPlaneRelay`: the "relay"
of the 3GPP user plane protocol stacks, i.e. the `TrafficFlowFilter` that
picks the tunnel and the `GtpUser` that tunnels. The base stations'
`gtpUserX2` stays a submodule of the node. In `Upf` and `PgwStandard`, an
INET `MessageDispatcher` (`rd`) below the relay passes the user data to the
data network interface (`dnPpp`), the Ethernet session bridge or the
Neighbor Discovery responder, by the service it is for.

Configurations and code written for v1.7.0 may need these updates:

- **Submodule paths**: the `gtpUser` and `trafficFlowFilter` of a base
  station are now `relay.gtpUser` and `relay.trafficFlowFilter`, and the
  `gtp_user` and `trafficFlowFilter` of `Upf` and `PgwStandard` are now
  `relay.gtpUser` and `relay.trafficFlowFilter`. Ini keys that address them
  must be updated accordingly.

- **Gate names**, named after what the gates carry: `GtpUser`'s
  `trafficFlowFilterGate` and `pppGate` are now `userDataIn` and
  `userDataOut`, and `TrafficFlowFilter`'s `internetFilterGateIn` and
  `gtpUserGateOut` are now `in` and `out`. Only networks that use these
  modules outside the Simu5G nodes, and code that refers to the gates by
  name, are affected.

### Core network nodes: the N6 interface, and IPv6 on the nodes themselves

- The data-network interface of `Upf` and `PgwStandard` (`dnPpp`) is no
  longer in the node's interface table. It belongs to the user plane, which
  is wired around the node's network layer, and when the node's own IP stack
  routed over it, the result was a crash: at the first IPv6 Neighbor
  Discovery message with `hasIpv6 = true`, or at a UPF's own IPv4 traffic
  towards the data network. The address configurator no longer assigns
  `dnPpp` a subnet, so automatically assigned addresses elsewhere in the
  network may be numbered differently. In the examples this affects
  `nr/mec/requestResponseApp`, whose results change.

- A base station with `hasIpv6 = true` no longer crashes. Its network layer
  sends Neighbor Discovery to the cellular NIC, which is wired to the user
  plane rather than to the network layer. As a workaround, the new
  `cellularNdSink` (`CellularNicNdSink`) discards these packets.

### Other

- **D2dBinder declared in the network**: a network with D2D-capable nodes
  (`hasD2D = true`) must now declare a `d2dBinder: D2dBinder` submodule next
  to `binder`. It is no longer created on the fly by the first D2D module that
  needs it, and initialization fails without it. The D2D example networks
  declare it.

- **Bug fixes**:
  - Header compression on a 5G core bearer with a suppressed SDAP header
    aborted the simulation at the first packet.
  - A handover target built a static bearer without its configuration, so
    the bearer lost header compression (causing an abort at the first
    downlink packet), its QoS profile and its SDAP QFI mapping. In addition,
    an on-demand bearer at the target could take the static bearer's DRB
    id. The bearer configuration now travels with the handover context.
    On-demand bearers keep their DRB ids across a handover, which swaps
    bearer entity names in some results.
  - Downlink that the handover source forwarded after the handover had
    completed was held at the target indefinitely, i.e. lost.
  - UE-to-UE traffic through the core network towards a UE attached
    nowhere aborted the simulation; it is now dropped. For an NE-DC
    destination UE, such traffic was tunneled to the secondary instead of
    the master.
  - The QoS-aware scheduler of a base station whose first QoS profiles
    arrived after the scheduler's creation never saw any profiles.
  - `CbrSender`, `BurstSender` and `VoipSender` waited forever, sending
    nothing, when `destAddress` was a literal address, or of the forms
    `host(ipv6)` or `host%interface`.
  - ROHC treated the payload of a non-first IPv4 fragment as a transport
    header.
  - X2 handover data was routed to X2 gate 0 by default, which is the CoMP
    manager's gate when CoMP is enabled.
  - The master eNodeB of the dual-connectivity examples (dualConnectivity,
    dualConnectivity_multicell, test_numerology, test_tdd) ran a D2D stack,
    although none of their UEs is D2D-capable.
  - Serializing an application packet, as PCAP recording, emulation and
    computed checksums do, aborted the simulation: `CbrPacket` and
    `BurstPacket` had no serializer, and `VoipPacket` could not be
    serialized at `VoipSender`'s default packet size of 40 bytes. The VoIP
    packet's wire format no longer contains the receiver's arrival and
    playout times. In addition, a deserialized `VoipPacket` lost its
    timestamp, so `VoipReceiver` computed wrong end-to-end delays in
    emulation.
  - Memory leaks: the H-ARQ mirror buffers and the conflict graph of the
    D2D base station MAC, the per-SDU bookkeeping of the NR RLC AM TX
    entity, and the flow descriptor of every RLC RX entity were never
    freed.

- **Node layouts**: `LteUe`, `NrUe`, `Upf` and `PgwStandard` are laid out on
  INET's node-base grid. The UPF and the PGW are drawn as two stacks: the
  core network node's own stack, and the user plane relay with its
  data-network interfaces. In `eNodeB` and `gNodeB`, the cellular NIC is
  drawn in a box of its own to the right of the node's stack, as it is not
  an interface of the node's network layer. The cellular NICs are taller,
  with their upper modules in two columns, one per direction.

- **Inspectors**: the runtime state of the modules (counters, tables,
  per-UE and per-bearer state) is now `WATCH`ed throughout, so it can be
  examined in Qtenv's inspectors. Watches of mere copies of parameters
  were removed, and the obsolete `WATCH_MAP`, `WATCH_VECTOR` etc. macros
  were replaced by plain `WATCH()`, which displays containers since
  OMNeT++ 6.4.

- **Documentation**: the NED documentation was revised throughout. All
  parameter and gate comments were reworded where they were unclear, and
  wrong ones were fixed (e.g. swapped address and port comments in two MEC
  apps). Every example network now describes its topology, and incorrect
  3GPP deployment-option claims were removed. The index page now has
  starting points for browsing. README, INSTALL and the website were
  brought up to date (opp_env as the recommended installation method, the
  development history since v1.3), and the website now serves the NED
  documentation of the latest release instead of that of v1.3.0.

### Validation

- **Fingerprint tests**: every change was checked against the fingerprint
  suite in release and debug mode. The suite grew from 202 to 222
  configurations with the IPv6, IPv4v6, ROHC, Ethernet and Unstructured
  examples, and with a static bearer that hands over with header
  compression. Changes meant to preserve behavior had to leave the
  fingerprints unchanged, or, where module ids or the order of
  same-instant events moved, to leave `~tNl` and the recorded results'
  values unchanged.

- **Module tests**: the new `tests/module` suite, modeled on INET's, runs
  small simulations and checks their outcome (`make moduletests`). It covers
  the configurations a session cannot have, checking both the exit code and
  the error message, the frame fields that an Ethernet session's QoS rules
  can read, and core networks whose nodes run IPv6. A module test may carry
  C++ code, e.g. module classes of its own; the runner compiles it into a
  test executable linked with Simu5G and INET.

- **Unit tests**: `RohcCompression` covers profile selection, state
  transitions, refreshes and CID allocation. `EthernetSessionBridging`
  checks the UPF's bridge against TS 23.501 5.8.2.5.3, one case per sentence
  of the spec. VLAN-scoped flooding, which is not modeled, is a recorded
  expected failure. `AppPacketSerializers` serializes the packets of the
  CBR, burst and VoIP senders at several sizes and checks that they read
  back as sent.

### Requires INET 4.7 and OMNeT++ 6.4

Simu5G now requires INET 4.7 and OMNeT++ 6.4; INET 4.5.4 and OMNeT++ 6.3 are no
longer supported. The newer INET is needed for the IPv6 sessions (INET 4.7 has
significantly improved IPv6 support), and the newer OMNeT++ for the newly added
`WATCH`es that display complex data structures. CI builds against INET-4.7.0 and
OMNeT++ 6.4.0, and the fingerprint baselines were re-recorded for them. `~tNl`
did not move in any configuration, so the upgrade itself does not affect the
traffic between network nodes.


## v1.7.0 (2026-09-14)

The most significant change in this release is bearer and QoS management, which
now follows the architecture of a real 5G system much more closely: data radio
bearers are described by explicit configuration modeled on the spec's own
records (TS 38.331 bearer configuration, 5QI characteristics, per-direction
QoS-flow classification rules), authored centrally in the new
`BearerConfigurator` module and delivered to the protocol layers that enforce
them. This replaces the implicit on-demand creation of bearers, the packet-name
heuristics and the scattered per-module parameters of earlier releases, and SDAP
is on by default in every network with a 5G core. Dual connectivity gained NE-DC
support, SCG bearers and per-bearer split configuration, and the D2D machinery
moved out of the core LTE/NR stack into a package of its own, behind a `hasD2D`
switch. Buffer status reporting and uplink scheduling moved to the spec's
per-logical-channel-group granularity, which is also what lets the authored QoS
profiles reach the uplink scheduler at all. On the channel model, the 3GPP
propagation formulas were audited against the reports, fixed, covered with unit
tests, and factored into a class family with RAT-neutral names. Changes were
validated using fingerprint, statistical and unit tests (details at the end of
this entry). This release, like all releases since v1.3.1, was developed by
Andras Varga and the OMNeT++ core team.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and
OMNeT++ 6.1 through 6.4.

### Bearer configuration centralized: the BearerConfigurator module

Every data radio bearer is now described by an entry in the tables of
`BearerConfigurator`, a new module that exists once per cellular network,
alongside the `Binder`. It combines, in one network-wide service, decisions
that a real system distributes between the core network and the RAN (in 5GS,
the SMF controls sessions and QoS flows while the NG-RAN maps flows onto
DRBs; in EPS, the roles are spread across the MME and the eNB); the
signaling that would carry the configuration is not modeled, and within the
model the RAN never authors a bearer of its own.

- **`staticDrbs`** is the network's bearer configuration: one entry per
  bearer per UE, modeled on the DRB-ToAddMod and RLC-BearerConfig records of
  TS 38.331. A static bearer is configured and established up front, in the
  last initialization stage, so traffic finds it in place. Entries name
  their UE by module path (patterns allowed, so one entry can describe a
  bearer of many UEs), and the configuration follows the UE from cell to
  cell.

- **`onDemandDrbs`** describes bearers created when traffic first matches
  them. An on-demand bearer's properties always come from its definition
  entry, never from the packet that triggers it, and a flow that no
  definition covers is a configuration error. The parameter's default value
  keeps unauthored configurations working: it carries the well-known
  packet-name classes (`VoIP*`, `gaming*`, `VoD*`) as ordinary catch-all
  definitions for SDAP-less stacks, and a single header-suppressed default
  DRB for stacks with SDAP.

- An entry states its architecture with the required **`coreNetwork`**
  field: a `"5gc"` bearer is selected by the QFIs mapped onto it
  (`mappedQfis`; needs SDAP in the stack), an `"epc"` bearer by packet
  filters (`filters`, each an `inet::PacketFilter` -- a message-name pattern
  or an `expr(...)` expression). Further fields include the QoS profile of
  the bearer's flows (`gbr`, `packetDelayBudget`, `packetErrorRate`,
  `qosPriorityLevel` -- 5QI characteristics, pushed into the eNB/gNB MAC for
  QoS-aware scheduling), `rlcMode` and `lcg`, `pduSessionType`, `isDefault`,
  `suppressSdapHeader`, and the dual-connectivity fields described below.
  See the `BearerConfigurator` NED documentation for the full schema and the
  modeling abstractions.

- **`drbProfiles`** allows named bearer profiles to be defined: a profile
  groups field values (QoS characteristics, `rlcMode`, and so on) under a
  name, and an entry that references it via its `profile` field need not
  spell those fields out itself -- the profile supplies defaults for the
  fields the entry does not state. A commonly used subset of the
  standardized QoS characteristics rows is predefined: `"qci-1"`..`"qci-9"`
  (TS 23.203) and `"5qi-1"`..`"5qi-9"` (TS 23.501) can be referenced without
  being defined. A row carries what the spec standardizes and nothing else.

- The RLC mode and the logical channel group are RAN choices **derived from
  the QoS profile** when a definition does not state them: a packet error
  rate at or below `amPerThreshold` gets RLC AM (a PER target that HARQ
  alone cannot meet gets ARQ), and the priority level is bucketed into an
  LCG by `lcgPriorityBounds`.

- DRB identities moved to the 3GPP range: **`drbId` is 1..32** (TS 38.331
  DRB-Identity).

- D2D and multicast bearers are outside the definition system: they are
  sidelink bearers, whereas the tables describe infrastructure (Uu)
  bearers. They are established with a fixed configuration (RLC UM, LCG 3).

This replaces every previous bearer-configuration surface, so
configurations that used one of them need updating:

- **`NrSdap.drbConfig` is gone**; its role is taken by `staticDrbs`. An old
  entry like `{"drb": 0, "ue": 2049, "qfiList": [1, 2], "rlcType": "UM"}`
  becomes `{coreNetwork: "5gc", ue: "ue[0]", drbId: 1, mappedQfis: [1, 2],
  rlcMode: "UM"}` -- the UE is named by module path rather than node id, and
  both ends of the bearer are configured from the one entry, so the
  two-sided "rlcType must agree" pitfall of v1.6.0 no longer exists.

- **The packet-name traffic classifier is gone.** `Ip2Nic` no longer sorts
  packets into conversational/streaming/interactive/background classes; its
  `conversationalRlc`, `streamingRlc`, `interactiveRlc` and `backgroundRlc`
  parameters no longer exist, and the `LteTrafficClass` enum was removed
  (what the scheduler actually consumed all along was the logical channel
  group). The old name-based classes survive as the default `onDemandDrbs`
  rows, so configurations that relied on the defaults behave as before;
  configurations that set the removed parameters state `rlcMode` (and
  `lcg`) on bearer definitions or profiles instead.

- Packet-triggered establishment can be disabled with the new
  `establishBearersOnDemand` parameter of `NrSdap` / `Ip2Nic`, making the
  static configuration the only source of bearers (see the
  `VoIP-DL-MultiQfi-NoOnDemand` configuration of `nr/standalone_drb`).

### QoS flow classification: the dlQfiRules and ulQfiRules parameters

Which QoS flow (QFI) a packet belongs to is now authored configuration as
well, once per direction at its ingress: `BearerConfigurator`'s `dlQfiRules`
are delivered to the `TrafficFlowFilter` at each core-network tunnel entry
(modeling the packet detection rules the SMF installs into a UPF), and
`ulQfiRules` to each UE's new `QosFlowClassifier` module (modeling the QoS
rules NAS signaling installs into a UE at PDU session establishment). A rule
matches with an `inet::PacketFilter` and assigns either a fixed `qfi` or the
packet's DSCP field read as the QFI (`dscpAsQfi`); rules are evaluated in
order, first match wins.

Previously the DSCP-as-QFI mapping was hardcoded in `TrafficFlowFilter`, and
at the UE only reflective QoS could assign an uplink QFI. The `dlQfiRules`
default value, `[{dscpAsQfi: true}]`, preserves the old downlink behavior. A
UE-classified uplink QFI now survives to the core network, and the new
`reflectiveQosOverridesQfi` parameter of `NrSdap` arbitrates between a
classified QFI and a reflective QoS match. `NrSdap`'s `useDscpAsQfiFallback`
parameter was removed; a `{dscpAsQfi: true}` rule in `ulQfiRules` expresses
the same policy, authored where the other classification rules live.

### SDAP on by default in 5G standalone networks

`hasSdap`, which used to default to false everywhere, is now derived from
the network's core: every example network built around a `Upf` sets
`**.cellularNic.hasSdap = default(true)` -- the standalone, MEC, cars,
videostreaming and emulation networks all follow. A gNB-served UE in these
networks therefore runs the SDAP sublayer and QFI-based flow-to-DRB mapping,
as a standalone deployment does, and is configured with `"5gc"` bearer
definitions; the EN-DC networks (an LTE core with NR secondaries) remain
deliberately SDAP-less, matching the architecture they model. **Set
`hasSdap = false` explicitly to keep a 5GC-cored simulation on the old
SDAP-less stack.**

Whether a bearer's packets carry the SDAP header on the wire is now a
per-bearer decision (TS 38.331 sdap-HeaderDL/UL), stated with the
`suppressSdapHeader` definition field and verified per packet at the sender:
suppression is only sound while a single QoS flow rides the bearer, and a
second flow showing up stops the simulation with an error instead of
silently mixing flows. The default (unauthored) DRB is header-suppressed, so
turning SDAP on does not by itself change what the example simulations put
on the air -- their re-recorded fingerprints confirm the packet histories
byte-identical -- but the NIC's module structure changes: an `sdap`
submodule and a `qosFlowClassifier` appear.

D2D (sidelink) traffic does not pass through SDAP: SDAP sits between the
core network and the UE, and sidelink flows never touch the core. D2D flows
work identically whether the stack has SDAP or not.

### Dual connectivity: NE-DC, SCG bearers, split-bearer configuration

NE-DC -- dual connectivity with an NR master and an LTE secondary -- now
works end to end. The code had NE-DC in its DC role vocabulary but assumed
an LTE master in several places (per-leg id pairing, UE resolution, leg
steering, the X2 mux keying of secondary-leg uplink PDUs); those now read
the actual technologies off the configuration, and a flow's anchor is the
master's cell group whichever technology that is. The `NeDualConn` example
network moved onto a proper 5GC core, making it the first dual-connectivity
example with SDAP; its new MultiQfi configurations carry SDAP-headered flows
across both legs of a DC bearer.

A bearer definition can now state its dual-connectivity layout:

- **`legs`**: the cell groups that serve the bearer -- one of `"MCG"` /
  `"SCG"`, or both for a split bearer (TS 37.340); a leg element can also
  override the RLC configuration it inherits from the entry. An SCG bearer's
  PDCP still terminates at the master node (an MN-terminated SCG bearer):
  the core network delivers the UE's traffic there, and every PDU crosses to
  the secondary over X2.

- **`primaryPath`**, **`ulDataSplitThreshold`**, **`ulLegSelection`**,
  **`dlLegSelection`**: which leg a split bearer's PDUs take. The uplink
  follows the TS 38.323 shape: the UE stays on the primary path until the
  amount queued in its legs' RLC buffers reaches the threshold, then uses
  both legs -- by default the less-loaded one per PDU, or as the
  `ulLegSelection` expression directs. Steering is by buffer occupancy;
  previously each packet's leg was decided from its IP type-of-service
  marking.

The `TechnologyDecision` module was removed together with the mechanism it
implemented: **IP type-of-service markings no longer influence leg steering
or stack selection**. For a non-DC dual-stack UE, the stack a flow uses
follows from the UE's attachment (the `useNrCondition` parameter, default
`typeOfService >= 10`, is gone); for DC split bearers, steering is the
per-bearer configuration above. Configurations that set
`technologyDecision.typename` or relied on ToS-based selection need
updating.

### Uplink scheduling and buffer status reporting

Buffer status reporting and uplink scheduling were reworked to the
granularity the spec reports at, the logical channel group. Previously the
eNB/gNB kept one aggregate backlog mirror per UE, the two BSR paths
disagreed about what the UE's backlog is, and the QoS-aware scheduler's
uplink half never saw a bearer's QoS profile at all; a UE with uplink
bearers in more than one logical channel group was scheduled badly, and in
the worst case starved.

- **BSRs report per logical channel group** (TS 36.321 / TS 38.321 sec
  5.4.5). `MacBsr` carries a per-LCG size array next to the total, and the
  eNB keeps one backlog mirror per (UE, LCG) -- the new `UlBacklogRegistry`
  -- instead of one per UE, filed under a pseudo-connection with LCID 0. The
  uplink scheduler's candidate set carries the per-group pseudo-connections,
  so a group is what gets scheduled. MAC control elements occupy no bytes on
  the wire, so the finer report costs nothing there.

- **A piggybacked BSR no longer hides the backlog of unscheduled
  connections.** The standalone BSR summed all uplink connections, but the
  BSR piggybacked on a data PDU summed only the connections in that TTI's
  schedule list -- so a connection that scheduling passed over never became
  visible to the eNB, which sizes grants from the reported value. Both paths
  now compute the report the same way (each connection's occupancy plus, for
  a connection with backlog, one RLC header of its mode). In the new
  cross-LCG example the lower group's VoIP flows used to deliver 32-37 of
  ~1000 packets over 20 s, at ~10 s mean frame delay, with ~45% of the
  cell's capacity idle -- starvation by invisibility rather than by
  priority; they now deliver all of them.

- **An uplink grant is sized from the UE's whole reported backlog.** A grant
  is one transport block for the whole UE, which the UE's own LCP then
  divides among its channels; it was sized from the mirror of the single
  group whose pseudo-connection won the scheduling round, so a UE with
  backlog in two groups could never be granted more than the winning group's
  worth in a TTI, however idle the cell. With both of its groups loaded, the
  cross-LCG example now delivers 13.5% more, and its lower-priority flows go
  from 2.3-2.7 s mean frame delay to 33-79 ms.

- **QoS-aware uplink scheduling weighs a group by its bearers' profiles.**
  `QOS_PF`'s uplink half looked a pseudo-connection's LCID up as a DRB id,
  which no bearer can occupy, so every UE ran at neutral weight (with a
  warning per TTI) and authored QoS profiles never reached uplink scheduling
  at all. A group's weight now comes from the QoS profiles of the DRBs
  established in it, aggregated to the most demanding member on each axis
  (lowest priority level, GBR if any, tightest delay budget and error
  target).

- **The priority weight no longer depends on the priority scale.**
  `QoSAwareScheduler` weighed a bearer by `1/(qosPriorityLevel+1)`, so how
  strongly two bearers discriminate depended on the absolute size of their
  priority numbers rather than their relation: the same pair of services
  weighed 4:3 when authored from the QCI catalog (priorities 2 and 3) and
  31:21 from the 5QI catalog (20 and 30). The weight is the pure reciprocal
  `1/qosPriorityLevel` now, so only priority ratios matter and the two
  catalogs discriminate identically. **`qosPriorityLevel` is also validated
  against the 3GPP 1..127 range when the definition is parsed**: an absent
  (0) or out-of-range level used to rank a bearer silently above every
  legitimate priority. Mixing the two catalogs in one network is still
  wrong, because the absolute values drive the `lcgPriorityBounds`
  bucketing.

- **Connections of the same LCG are served fairly.** The UE's LCP served the
  connections of a logical channel group in registration (that is, bearer
  establishment) order, and served each one's entire backlog before looking
  at the next -- so of two backlogged same-LCG bearers the first-registered
  one took the whole grant, and the other starved at trivial load. A group's
  backlogged connections are now served round-robin, one unit per turn (one
  virtual-buffer SDU, or one PDU carve in the NR wire format), and the
  starting position rotates across TTIs so the granularity bias averages out
  instead of always favoring the same connection. LCG index order remains
  strict priority. TS 36.321 / TS 38.321 sec 5.4.3.1: logical channels of
  equal priority should be served equally.

- The `QOS_PF` proportional quota is computed per node, as its own
  documentation says, but was filed under the node's best-scoring
  connection, so the node's other connections found no quota and were
  granted uncapped. Unreachable while a UE had a single uplink connection,
  routine once uplink backlog is tracked per group.

- The fossil two-phase LCP skeleton inherited from SimuLTE was removed from
  `LcgScheduler`: an unreachable "switch to best effort" branch, and a token
  bucket computed from hardcoded placeholders that nothing ever read. A real
  prioritized bit rate remains future work -- this removes the pretense of
  one, not the plan for one.

Smaller fixes in the same area: a grant carries the blocks of every codeword
the UE was allocated (dormant today, as uplink allocations are
single-codeword, but it would have gone live with multi-codeword uplink); an
idle D2D connection no longer adds an RLC header to the D2D buffer status
report; the LTE UE's buffer status reports account for RLC header bytes; a
triggered BSR is reported even when the buffers have drained to zero by
reporting time; the standalone BSR the UE main loop schedules is actually
sent; the NR and D2D grant headers are sized in bytes, as plain LTE's are;
and the UE's uplink scheduler clears its scheduled-bytes list each TTI
instead of accumulating an entry per (connection, codeword) for the whole
run. For code that subclasses the MAC: what one connection contributes to a
report is `LteMacUe::computeConnectionBacklog()`, the rule both reporting
paths draw on, and `appendBsr()` returns the size it reported instead of the
caller computing it a second time.

These changes move the results of uplink simulations: measurably wherever a
UE has more than one backlogged uplink bearer, and by design where its
bearers span more than one logical channel group. A simulation whose UEs
each have a single backlogged uplink bearer and no sidelink traffic is
unaffected -- keeping those runs byte-identical was the acceptance test each
of these changes was held to. Five new tests in the `tests/unit` suite pin
the contracts: `QosSchedulerWeight`, `LcgSchedulerFairness`,
`UeBsrReporting`, `EnbUlBacklog` and `EnbGrantFolding`.

### D2D support factored into a separate package

All device-to-device (D2D) code has been moved out of the core LTE/NR stack
into a dedicated `simu5g.stack.d2d` package, and D2D is enabled per node via
a single `hasD2D` switch. The core LTE/NR modules no longer contain any D2D
machinery, and clean (non-D2D) nodes no longer construct it. D2D remains a
research prototype and is not based on any specific 3GPP specification.

- **`hasD2D` node switch.** `LteUe` and `eNodeB` (and, by inheritance,
  `NrUe`, `gNodeB`, `LteCar`, `NrCar`) gained a `bool hasD2D =
  default(false)` parameter. Setting `**.hasD2D = true` on a node (or a
  whole fleet) selects the D2D-capable `cellularNic` variant for that node;
  an explicit `cellularNic.typename` still works and takes precedence.
  Previously D2D was turned on by naming the D2D NIC type itself
  (`*.ue[*].cellularNic.typename = "LteNicUeD2D"`), and the NIC's
  `d2dCapable` parameter told the modules inside it which variant they were
  in. **That parameter no longer exists**; the node switch has taken over
  its role.

- **D2D module types moved to `simu5g.stack.d2d`**, and everything that had
  no D2D type of its own gained one -- D2D used to be baked into the plain
  `NrNicUe`/`NrNicEnb` and their submodules on the NR side, and into shared
  modules such as `RlcMux`, `Ip2Nic`, `LteAmc`, `Rrc` and
  `HandoverController` on both. The package holds: NICs `LteNicUeD2D`,
  `LteNicEnbD2D` and the new `NrNicUeD2D`, `NrNicEnbD2D`; MACs
  `LteMacUeD2D`, `LteMacEnbD2D`, `NrMacUeD2D`, `NrMacGnbD2D`, with the D2D
  AMCs `LteAmcD2D`/`NrAmcD2D` and the D2D uplink schedulers; PHYs
  `PhyUeD2D`, `PhyEnbD2D` with the `D2dChannelModel`; `RlcMuxD2D` and the
  D2D UM entity types; `Ip2NicD2D`; `RrcD2D`, `HandoverControllerD2D`,
  `D2DModeController` and the mode-selection policies; and the new
  `D2dBinder`, which holds the global D2D state the `Binder` used to.
  Module typenames in ini files are unqualified, so these package moves do
  not break existing ini files, and most of these types are selected
  automatically by the D2D NIC anyway.

- **The D2D parts of RRC live in `RrcD2D`.** The mode controller and the
  mode-selection submodule moved out of the core `Rrc` compound into
  `RrcD2D`, the subclass the D2D NICs select; core `Rrc` sheds its D2D
  wiring, and with it the `hasD2DModeController` switch (a D2D RRC always
  has the controller). Switching the periodic mode selection on
  (`rrc.hasD2DModeSelection`, set by the D2D eNB/gNB NIC) and choosing its
  policy (`cellularNic.rrc.d2dModeSelection.typename`) work as before, so
  ini files that select a policy are unaffected.

- **D2D is a project feature** (`Simu5G_D2D`, enabled by default), so Simu5G
  can be compiled without the D2D code and examples.

Clean NR nodes no longer construct any D2D machinery, so they no longer run
the periodic mode-selection tick or record D2D statistics -- the `-nan` D2D
scalars that used to appear in non-D2D runs are gone.

### Channel model: the 3GPP propagation formulas audited and fixed

The stochastic channel model's path loss, LOS probability, shadowing and
penetration-loss formulas were audited line by line against the reports they
implement (TR 36.814, TR 36.873, TR 38.901), and the defects found were
fixed. Among others:

- LOS probability: UMa used the UMi formula; RMa's and SMa's exponential
  decay constants were swapped; InH lost a 0.54 factor beyond 49 m; and the
  TR 38.901 LOS-probability overrides were never dispatched, so the
  TR 36.873 formulas ran in their place.

- Path loss: RMa and SMa switched to the post-breakpoint slope at the wrong
  distance and evaluated the carrier frequency in the wrong unit; breakpoint
  distances now use the 3.0e8 m/s propagation speed the reports define; the
  TR 38.901 UMa path never drew the 1 m effective environment height and
  missed the tall-UE height draw, and its delegated suburban path aborted,
  or dropped the distance.

- Shadowing: several scenarios chose the shadowing sigma with a breakpoint
  distance inconsistent with the one their path loss used (or with zero), so
  the wrong sigma applied around the breakpoint.

- Building penetration: the O2I model is selected by scenario rather than by
  carrier frequency; TR 36.873's is the flat 20 dB the report specifies;
  TR 38.901's high- and low-loss models were swapped, and its selector
  parameter could never take effect.

Channel state is also keyed correctly now: LOS, shadowing and fading state
belong to a link (a transmitter-receiver pair), not to a node, and the
LOS/shadowing draw is re-anchored each time a link moves a correlation
distance instead of being drawn once per run. D2D receptions are recorded
under the D2D statistics (`rcvdSinrD2D`) instead of the uplink ones, and the
one-to-many (D2D multicast) reception path runs the same SINR and
reception-decision code as everything else.

These fixes change the statistical results of simulations that use the
affected scenarios and models -- in some cases substantially (a swapped
decay constant or penetration model is a many-dB error). To keep the
formulas fixed, they are now covered by tests: the new `tests/unit` suite
grades each implementation against oracle values produced by scripts
transcribed verbatim from the reports, and the new `simulations/channelmodel`
example directory (23 fingerprint configurations) exercises every
propagation formula, both delegation chains, penetration, tall-UE handling,
fading and the sectorial antenna pattern in full simulations.

### Path loss formulas factored into a PathLossModel strategy family

The per-3GPP-study propagation formulas (TR 36.814, TR 36.873, TR 38.901),
previously encoded as inheritance depth in the channel-model class chain, now
live in a stateless strategy class family: `PathLossModel` (abstract) with
concrete `Tr36814PathLossModel` <- `Tr36873PathLossModel` <-
`Tr38901PathLossModel` (the inheritance mirrors each study's own formula
fallback to the previous study, e.g. TR 36.873 has no SMa formulas of its own
and falls back to TR 36.814's). `StochasticChannelModel` owns one strategy
instance and delegates path loss, LOS probability, shadowing and angular
attenuation to it. Which study to use is selected with the new
`pathLossType` string parameter (`"Tr36814"`, `"Tr36873"` or `"Tr38901"`;
default `"Tr36814"`). Everything else -- fading, interference, SINR assembly,
the reception decision -- is unaffected by the choice of study and stays
shared code.

### Channel-model classes and NED types renamed

      LteChannelModel             ->  ChannelModelBase
      LteRealisticChannelModel    ->  StochasticChannelModel
      LteDummyChannelModel        ->  IdealChannelModel
      ILteChannelModel            ->  IChannelModel
      NrChannelModel              ->  Tr36873ChannelModel
      NrChannelModel_3GPP38_901   ->  Tr38901ChannelModel

The old names implied an LTE/NR split which was never actually there -- any
channel model can serve either an LTE or an NR carrier; what varies is which
3GPP propagation study supplies its formulas, and the new names say so.
`StochasticChannelModel` says how the model works rather than how good it
is: its impairments are drawn from the distributions of a 3GPP propagation
study, as opposed to being computed from the geometry of an actual
environment, and as opposed to the impairment-free `IdealChannelModel`.

`Tr36873ChannelModel` and `Tr38901ChannelModel` are NED-level presets of
`StochasticChannelModel` (no C++ class of their own) that only override the
`pathLossType` default, to `"Tr36873"` and `"Tr38901"` respectively; they are
now named after the propagation study they select, which is the only thing
that distinguishes them. Both extend `StochasticChannelModel` directly -- the
former `NrChannelModel_3GPP38_901 extends NrChannelModel` chain carried no
setting from one preset to the other.

Configurations that name the old NED types explicitly (`@class` overrides,
ini `typename`/`like` selectors, etc.) need to be updated to the new names.

### NIC parameter renamed

`LteNicBase`'s `lteChannelModelType` parameter, which selects the channel-model
NED type plugged into a NIC's `channelModel[]` submodule vector, is renamed to
`channelModelType`. `NrNicUe`'s `nrChannelModelType`, which selects the NR leg
of a dual-leg NIC, keeps its name -- it names a real distinction (the NR leg
of a two-leg NIC), not an accident of the old taxonomy.

Configurations (ini files, NED parameter assignments) that set
`lteChannelModelType` need to rename it to `channelModelType`; the old name
is silently ignored rather than rejected, so a configuration using it stops
taking effect without any error being raised.

### D2D channel math factored into D2dChannelModel

The device-to-device channel math -- D2D RSRP/SINR computation, D2D
interference, and the D2D reception decision -- used to be built into
`LteRealisticChannelModel` itself, so every node's channel model carried it
whether the node had D2D or not. It now lives in `D2dChannelModel`, a
subclass of `StochasticChannelModel` in the D2D package, which is the
channel model of the D2D NICs (their `channelModelType` default) on every
propagation study: the inherited `pathLossType` parameter selects TR
36.814, 36.873 or 38.901 as usual. The `d2dInterference` parameter and the
`rcvdSinrD2D` statistic moved with the code; neither exists on the non-D2D
channel models anymore.

D2D configurations normally need not select a channel model at all: the
D2D NICs default to `D2dChannelModel`, and the study is stated with
`pathLossType`. The core channel models no longer handle D2D
transmissions.

### NrPhyUe removed

`NrPhyUe` was behaviorally identical to `LtePhyUe` (the receive path had
long been unified into the base class); it survived only as a marker class
for the `dynamic_cast<NrPhyUe *>` tests in `HandoverController`, which told
a dual-stack UE apart from a single-stack one -- for which purpose `NrNicUe`
gave BOTH of its legs an `NrPhyUe` (the long-standing "TODO fix this" there).
Those tests now ask the question directly: whether the controller has a
companion-leg `otherHandoverController` to coordinate with. That leaves
nothing for the marker class to do, so it is removed. Both legs of the
dual-stack UE NICs now run the same PHY types as the single-stack ones.

Configurations that name `NrPhyUe` explicitly should select `PhyUe` (see the
rename below) instead.

### PHY classes renamed

The PHY module classes are technology-neutral: both the LTE and the NR leg
of every node run the same classes, with per-leg behavior controlled by the
`isNr` parameter and the channel model plugged into the leg. The `Lte`
prefix is therefore dropped:

      ILtePhy       ->  IPhy
      LtePhyBase    ->  PhyBase
      LtePhyUe      ->  PhyUe
      LtePhyEnb     ->  PhyEnb
      LtePhyUeD2D   ->  PhyUeD2D
      LtePhyEnbD2D  ->  PhyEnbD2D

Submodule names (`phy`, `nrPhy`) and parameters are unchanged, so ini-file
keys are unaffected; only configurations that name the old NED types
explicitly (ini `typename` selectors, `like` clauses, `@class` overrides)
need updating to the new names. The `LtePhyFrameType` enum keeps its name --
it tags frame types and is not a PHY module class.

### Stack opened up for extension

The stack was systematically opened up for external projects that extend
Simu5G by subclassing its modules rather than patching them: some 350
methods across the stack's C++ classes were made virtual (guided by an
explicit rule about what is an extension seam and what is an invariant), the
`Rrc` compound's submodule types became parametric, the layout of a bearer's
legs is overridable, and per-leg identity (the leg's `MacNodeId`, its
gates) is resolved from module parameters instead of hardwired assumptions.
None of this changes behavior; the full fingerprint suite is byte-identical.

### Other

- **Mid-simulation node removal**: a node deleted mid-simulation no longer
  leaves state behind that crashes or corrupts the rest of the run: the
  `Binder` purges all per-node state when a node is unregistered, RRC tears
  down the bearers of a UE deleted mid-run, the AMC forgets D2D feedback
  peers that have left the simulation, and a D2D UM TX entity withdraws
  from the mode controller before it dies.

- **Handover**: X2-forwarded packets keep their protocol declaration and
  their QFI across the forwarding, and a stale QFI-to-DRB mapping left over
  from before a handover no longer misroutes flows afterwards.

- **RRC**: dynamic cell association no longer detaches a UE whose
  association scan finds no candidate cell. The serving-node lookup in
  `Binder::getServingNode()` no longer reads out of bounds.

- **PDCP**: `NrPdcpRxEntity`'s reorder window handles a full drain correctly
  (a window that emptied could go out of bounds), and the window shift after
  an in-order delivery no longer leaves the last slots stale -- stale slots
  matched unrelated sequence numbers, delivered SDUs from the wrong slot and
  eventually threw a range check. A new test fills the window to capacity.

- **Errors that stopped runs part-way** are fixed: D2D mode selection
  running before the first D2D CQI report threw `std::out_of_range` (the
  `SinglePair-modeSwitching-TCP` configurations of `lte/d2d` and `nr/d2d`,
  and `FileTransfer-D2D` of `lte/test_handover`, at seed-set 2); the MEC
  real-time video receiver stopped the simulation when a segment of an
  already-skipped frame arrived late, and now discards it as a real-time
  player would (`nr/videostreaming_dataset_generator UrbanNetwork`); and the
  `NrPdcpRxEntity` window defect above threw a range check
  (`nr/test_numerology MultiCell-CBR-UL`, at seed-sets 1 and 2).

- **Statistics**: the `rlcCellThroughputUl` / `rlcCellThroughputDl`
  declarations of `RlcMux` and `macCellThroughputD2D` of `NrMacGnbD2D` are
  removed. The cell-level throughput statistics were dropped in v1.6.0
  because their value was wrong (each cell reported the network-wide total),
  but these declarations came back with the D2D work without an emitter, so
  every `.sca` file has carried `-nan` rows for them since. The cell-level
  packet-loss statistics (`macCellPacketLossDl` / `Ul` / `D2D`) are live and
  unchanged.

- **GtpUser**: locally delivered packets (UE-to-UE within one network) keep
  their QFI.

- **D2D multicast**: late joiners of a multicast group get their RX leg, a
  remembered multicast flow belongs to its sender rather than just its
  group, and the overlapping multicast group ranges in the `nr/cars` example
  were fixed.

- **Examples**: `nr/standalone_drb` gained MultiQfi and on-demand-bearer
  configurations, `lte/tutorial` an on-demand-bearer configuration,
  `NeDualConn` the MultiQfi ones, and a new configuration demonstrates
  uplink QoS classification without the applications' cooperation. For the
  uplink scheduling work, `nr/standalone_drb` gained `VoIP-UL-CrossLcg` and
  `VoIP-UL-CrossLcg-Heavy` (a UE's uplink flows spread over two logical
  channel groups, the second with both groups loaded) and `lte/d2d` gained
  `OneToMany-UDP-D2D` (one D2D transmitter with four peers, the scenario in
  which a D2D buffer status report is built from more than one connection).

- **Tutorials**: `tutorials/nr` set `PacketSize` on its CBR senders, a name
  no `CbrSender` parameter has, so the value was ignored and every tutorial
  configuration ran with the 40 B default -- a 25x lighter load than the
  800 kb/s its comments promise, and than the identical copy under
  `simulations/nr/tutorial`. The parameter is spelled `packetSize` now, and
  the two run the same simulation.

- **Documentation**: the D2D package and its user-guide chapter, and the
  `BearerConfigurator` NED documentation, which describes the full bearer
  schema and labels its modeling abstractions honestly -- what is spec, what
  is Simu5G policy, and what is not modeled.

### Validation

- **Fingerprint tests**: every change was checked against the fingerprint
  suite, which grew from 157 to 202 configurations in this release, now in
  two CSVs (`simulations.csv` and `simulations_d2d.csv`, the latter
  requiring the D2D project feature), covering the channel-model scenarios
  and the new bearer, SDAP, dual-connectivity, cross-LCG uplink and
  multi-peer D2D configurations. Changes meant to preserve behavior had to
  leave the simulated traffic unchanged, as captured by the fingerprints.

- **Fingerprints are INET/OMNeT++ version specific**: the CSVs hold the
  values for INET-4.5.4 + OMNeT++ 6.3.0, the versions CI uses; other
  versions report mismatches, and they are expected. Over all 202
  configurations: OMNeT++ 6.4.0 moves `sz` in 181 and nothing else, as it
  writes the mean of an empty statistic as `nan` rather than `-nan`;
  INET-4.6.0 moves `sz` in all of them and `tplx`/`tilx` in 18 and 45; and
  INET-4.7.0 is then nearly inert (197 of 202 identical to 4.6.0, the other
  five `tplx`/`tilx` only). `~tNl` never moves, so the traffic between
  network nodes is unaffected by either version; and no combination
  produced errors. [This section was added post-release]

- **Statistical tests**: changes that alter behavior were validated by
  evaluating how they move the simulation results. The scalar results of
  the example simulations are kept as baselines in the
  [Simu5G-statistics](https://github.com/inet-framework/Simu5G-statistics)
  repository. They were re-recorded at each stage of development (after
  every result-changing commit for the uplink scheduling work), and each
  deviation was traced to the change that caused it. The repository's
  commit history records the effect of each stage on the results.

- **Unit tests**: the new `tests/unit` suite exercises classes directly,
  without running a simulation. The path loss, LOS probability, shadowing,
  penetration loss and antenna pattern of the 3GPP propagation models are
  graded against oracle values computed by a reference script transcribed
  verbatim from the reports. The MAC tests pin the QoS scheduler's weight
  function, the UE's division of an uplink grant among its connections, the
  backlog its buffer status reports announce, and the eNB's per-LCG backlog
  tracking and grant construction.


## v1.6.0 (2026-07-31)

This release adds a standards-compliant NR RLC to Simu5G. RLC Unacknowledged
Mode and Acknowledged Mode per TS 38.322 contributed by Esteban Egea Lopez have
been integrated into the mainline and are now the default on NR bearers. The RLC
entity modules were restructured into shared bases with LTE and NR concrete
implementations. The previously incomplete LTE RLC AM was reimplemented per TS
36.322 on the same architecture. Radio link failure detection with RRC
re-establishment was added. This release, like all releases since v1.3.1,
was developed by Andras Varga and the OMNeT++ core team.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and OMNeT++
6.1 through 6.4.

### NR RLC (TS 38.322)

Simu5G's RLC layer so far implemented only the LTE wire format (TS 36.322: FI
framing with concatenation, one sequence number per PDU), and NR bearers used
it as well. This release adds a faithful NR RLC:

- **Unacknowledged Mode**: `NrRlcUmTxEntity`/`NrRlcUmRxEntity` perform SI +
  byte-offset (SO) segmentation without concatenation -- one SDU or SDU
  segment per PDU, one sequence number per SDU, `NrRlcUmDataPdu` on the wire.
  Reassembly is byte-coverage based (`RlcUmReceptionBuffer`) over an SDU-SN
  window with `t-Reassembly`. The SN field length is selectable (6 or 12 bits).

- **Acknowledged Mode**: `NrRlcAmTxEntity`/`NrRlcAmRxEntity` perform SO
  segmentation with re-segmentation on retransmission (via
  `RlcRetransmissionBuffer`), `pollByte`/`pollPDU`-driven status polling
  with `t-PollRetransmit`, and reassembly with `t-Reassembly` and
  `t-StatusProhibit`, using the `NrRlcAmDataPdu`/`NrRlcAmStatusPdu` formats
  over a 12- or 18-bit sequence number window.

- **NR bearers use the NR RLC by default**: `BearerManagement` gained the
  `nrRlcUmEntityModuleType` and `nrRlcAmEntityModuleType` parameters (default:
  the new `NrRlcUmEntity`/`NrRlcAmEntity` compound modules), and selects them
  for every bearer that has an NR node at either end; LTE bearers keep the
  `lteRlc*` ones. RLC framing is a function of the RAT rather than a free
  choice, so there is no LTE/NR mix; TM, being transparent, is identical for
  both RATs and has no NR variant.

This changes results in every NR simulation: the NR wire format has different
per-PDU header sizes and a different segmentation/reassembly discipline than
LTE FI framing, so packet timing, delay and throughput shift. (The MAC and
scheduler groundwork for it -- one PDU per SDU or segment, several RLC PDUs
multiplexed into one grant, exact octet-aligned header sizing -- shipped in
v1.5.1 and is only now actually exercised.) A configuration that needs the
previous behavior can point `nrRlcUmEntityModuleType` and
`nrRlcAmEntityModuleType` back at the `LteRlcUmEntity`/`LteRlcAmEntity`
compounds.

The NR RLC UM and AM implementations were contributed by Esteban Egea Lopez
(Universidad Politécnica de Cartagena). The code was originally published as
the "Simu5G-1.3.1 RLC-AM" special release and rebased onto several Simu5G
versions since; adapting it to the current RLC architecture was done by Attila
Török (OpenSim Ltd).

### RLC entity modules restructured

The RLC entity module and class names were made consistent with their
surroundings (`RlcMux`, `RlcTxEntityBase`, ...), the AM "Queue" names were
normalized to "Entity", and each mode's two variants were factored into a
shared base with LTE and NR concrete subclasses (`RlcUmTxEntityBase` with
`LteRlcUmTxEntity`/`NrRlcUmTxEntity`, and likewise for the other three). The
common shell -- MAC plumbing, D2D mode-switch machinery, UL burst-throughput
accounting -- lives in the base; only buffering, PDU build, reassembly, window
and timer logic is mode-specific. The renames:

      UmTxEntity  ->  LteRlcUmTxEntity      TmTxEntity  ->  RlcTmTxEntity
      UmRxEntity  ->  LteRlcUmRxEntity      TmRxEntity  ->  RlcTmRxEntity
      AmTxQueue   ->  LteRlcAmTxEntity
      AmRxQueue   ->  LteRlcAmRxEntity

Configurations that name these NED types explicitly need to be updated. The
`NrRlcUmEntity` and `NrRlcAmEntity` compounds are subclasses of
`RlcUmEntityBase` and `RlcAmEntityBase` that bind their two sides to the NR
concrete entities with `tx.typename`/`rx.typename`.

### LTE RLC AM reimplemented per TS 36.322

Simu5G's original LTE RLC AM was derived from UMTS RLC (TS 25.322), it was
incomplete, and no simulation configuration used it. What it implemented was not
TS 36.322 compliant: the wire format was per-SDU fragmentation with a sequence
number per fragment (no concatenation, no FI/LI, no poll bit), retransmission
was driven by per-PDU timeouts that resent without any NACK, a PDU exhausting
its retransmissions was silently discarded with no radio link failure
indication, and status reporting was periodic rather than event-driven.

It has been reimplemented from scratch on the architecture of the NR AM
entity, whose TS 38.322 ARQ skeleton TS 36.322 shares; only the framing is
LTE-specific:

- One AMD PDU per MAC grant, built by concatenating queued SDUs and SDU
  fragments (FI framing, on the same PDU model the LTE UM entity uses). The
  built PDU, retained in the 512-entry (10-bit SN) transmission window, is the
  unit of ARQ.
- NACK-driven retransmission with the `ACK_SN` + NACK-list STATUS PDU (the
  same `StatusPduData` structure the NR AM uses, including SOstart/SOend byte
  ranges), re-segmenting a retained PDU into AMD PDU segments when the grant
  is smaller than the PDU.
- `pollPDU`/`pollByte`/`t-PollRetransmit` polling, `t-Reordering` and
  `t-StatusProhibit` at the receiver, and radio link failure at
  `maxRtxThreshold` retransmissions, wired to the same
  `BearerManagement` teardown and RRC re-establishment as the NR AM.

Since no configuration could use the old LTE AM, this does not affect existing
simulation results.

### Selecting RLC AM

Acknowledged Mode is now usable on both RATs, but nothing selects it by default:
every bearer stays in the mode it had before, so existing simulations are
unaffected. Two mechanisms choose the mode of a bearer, depending on whether
SDAP is in the stack.

Without SDAP, `Ip2Nic` classifies each packet into a traffic class by packet name
(`VoIP*` -> conversational, `gaming*` -> interactive, `VoDPacket*` -> streaming,
anything else -> background) and maps the class to an RLC mode with its
`conversationalRlc`, `streamingRlc`, `interactiveRlc` and `backgroundRlc`
parameters. They accept `"TM"`, `"UM"` and `"AM"`, and all four default to
`"UM"` (which is the pre-v1.6.0 behavior, kept for backward compatibility).

With SDAP in the stack (`hasSdap = true` on the NR NIC), `Ip2Nic` skips traffic
classification entirely and the mode becomes a property of the DRB: every entry
of `NrSdap.drbConfig` takes an optional `rlcType` field, again one of `"AM"`,
`"UM"` and `"TM"`, and again defaulting to `"UM"`. For example:

      *.gnb.cellularNic.hasSdap = true
      *.gnb.cellularNic.sdap.drbConfig = [
          {"drb": 0, "ue": 2049, "qfiList": [1, 2], "rlcType": "UM"},
          {"drb": 1, "ue": 2049, "qfiList": [3, 4], "rlcType": "AM"}]

Either way, both ends of a bearer must be configured with the same mode: each
node builds its own RLC entity from its own configuration, so a mismatch leaves
an AM entity facing a UM one. With `Ip2Nic`, this can be ensured by using `**.`
wildcards; with SDAP, the UE's `drbConfig` entry for a DRB and the gNB's entry
for the same DRB have to agree on `rlcType`.

Which entity type then implements the mode follows from the RAT, as described
above: an AM bearer with an NR node at either end runs the `NrRlcAmEntity`
compound, an LTE one `LteRlcAmEntity`. TM is available on both, and is the same
entity for both.

### RLC validation scenarios

The new `simulations/nr/rlc` and `simulations/lte/rlc` directories hold
protocol-validation scenarios for the two RLC implementations: a single UE
over `LteDummyChannelModel` -- which replaces propagation modelling with a
configurable per-direction packet error rate, so with independent HARQ
attempts the residual loss RLC sees is exactly `perDl^(maxHarqRtx+1)` -- with
deterministic CBR traffic and the loss process on its own RNG. The scenarios
sweep the error rate (`AM-Lossy`, with `UM-Lossy` as the no-ARQ contrast),
force segmentation and re-segmentation on retransmission (`AM-Segmentation`),
concatenation on LTE (`AM-Concatenation`), a transmission-window stall that
must recover (`AM-WindowStall`), and a scripted mid-run coverage loss that
must end in a radio link failure (`AM-RLF`) or in RRC re-establishment with
the flow resuming (`AM-RLF-Reestablish`). Three scenarios cover the common
usage patterns beyond a lossy downlink: `AM-Lossy-UL` (both RATs) runs the
flow uplink, through the UE MAC's strict grant accounting; `TCP-AM` carries a
TCP transfer over the lossy bearer, its acknowledgement stream putting data
through the reverse direction of the same bearer; and
`lte/test_handover VoIP-AM-Handover` runs bidirectional VoIP over AM with the
UEs moving through handovers.

Measured on both RATs: every AM configuration delivers every offered SDU at
every loss rate in the sweep, uplink and downlink -- the AM guarantee --
while UM loses the predicted residual fraction, and the per-attempt HARQ
error rate matches the configured error rate throughout. TCP makes steady
progress over a downlink losing half its transmission attempts, and the
handover scenario completes with zero application-level frame loss and no
entities left behind at the old cell.

Defects found in the NR AM implementation found using these scenarios
were fixed.

### Radio link failure and RRC re-establishment

The RLC AM transmitters declare a radio link failure when a PDU exceeds
`maxRtxThreshold` retransmissions (TS 38.322 5.3.2 / TS 36.322 5.2.1). This
is now wired to a full teardown of the link:

- `BearerManagement::scheduleRadioLinkFailure()` defers the teardown to a safe
  execution context (so that entity modules are never deleted from inside
  packet processing), then releases the link at both ends -- reaching the
  peer's `BearerManagement` through the `Binder` -- deleting the bearer's MAC
  (`deleteQueuesRadioLinkFailure()`, which also drops the node's in-flight HARQ
  feedback), RLC and PDCP state.

- `Ip2Nic` gained `releaseUe()`/`resumeUe()`, and drops a released peer's DL
  and UL packets for as long as its context is released, modeling the RRC UE
  Context Release. Without this, the application kept pushing packets at
  torn-down entities, which crashed; handover does not have this problem only
  because it redirects the traffic to a new cell.

- RRC re-establishment (TS 38.331 5.3.7) is modeled by its timers, the way
  handover signaling already is: `BearerManagement.t311` (cell selection) and
  `t301` (request to complete). When `t301` expires, the peer is un-released
  and its bearer re-establishes on demand. The default `t311 = 0s` disables
  re-establishment, that is, a radio link failure releases the UE to idle.

This is inert in simulations that do not use RLC AM, as only the AM entities
detect radio link failures.

### RLC statistics recorded on the bearer entities

The per-bearer RLC statistics -- `rlcDelay*`, `rlcThroughput*`, `rlcPduDelay*`,
`rlcPduThroughput*`, `rlcPacketLoss*` and their D2D variants -- are now recorded
on the RLC entity module of the bearer that produced them, instead of on an
`RlcMux`. **Configurations and analysis files that refer to these results by
module path need to be updated**, for example from

      SingleCell.ue[0].cellularNic.nrRlcMux.rlcDelayDl:mean

to the bearer entity that measured it, such as

      SingleCell.ue[0].cellularNic.nrRlc-um-1-1.rx.rlcDelayDl:mean

The old arrangement dates from when RLC was a single module per network
interface, with the per-connection entities being plain C++ objects inside it:
there was no per-bearer module to record on, so a receiving entity reached the
*other* node's mux through the `Binder` and emitted the sample there -- an
uplink measurement taken at the gNB was recorded as a result of the UE. Since
v1.5.0 the entities are modules in their own right, one per peer and radio
bearer, so each sample is now recorded where it is produced. Results for one UE
across its bearers are obtained by aggregating over its entity modules in the
analysis tool.

The cell-level statistics (`rlcCellThroughput*`, `rlcCellPacketLoss*`) were
**removed** rather than moved. The cell throughput was computed from a C++
`static` byte counter -- one counter for the entire simulation, not one per
cell -- so in any scenario with more than one cell, every serving node reported
approximately the network-wide total as its own cell throughput. (In
`lte/multicell`, both eNBs report the global figure; the true per-cell values
are about half of what was recorded.) The statistic was correct only in
single-cell scenarios, where it equals the sum of the per-bearer
`rlcThroughput*` results, which is how it can be obtained now.

The MAC layer's `macCellThroughput*` statistics (including the D2D variant,
which shared the same counter and thus mixed D2D and cellular bytes) had the
identical defect and were removed for the same reason; the per-UE
`macThroughput*` results remain. `macCellPacketLoss*`, which is computed
per-cell correctly, is kept.

Two side effects are worth noting. `rlcPacketLoss*` was emitted onto a module
that did not declare it, so it was never recorded at all; it now is. And
per-bearer results that used to be merged into one mux are visible separately
per bearer, which is what makes the two legs of a Dual Connectivity split
bearer individually measurable.

### PDCP mux renamed and refactored

`UpperMux` was renamed to `PdcpMux`: the old name said where the module sits
relative to the PDCP entities rather than which layer it belongs to, and did not
match its RLC counterpart `RlcMux` (the submodule was already named `pdcpMux`).
Like `RlcMux` in v1.5.2, it now maps DRBs to `toTxEntity` gate indices instead
of TX entity pointers, so dispatch is plain multiplexing.

Both muxes became replaceable submodules, with the new `IPdcpMux` and `IRlcMux`
module interfaces. Replaceability is partial: `BearerManagement` creates and
wires the per-bearer gates and registers the routing tables through the C++
classes, so an implementation has to subclass `PdcpMux` or `RlcMux`; what the
interface buys is type selection from NED and ini.

The NR-leg flag moved off `PdcpMux`, which never read it, onto its only reader,
`Ip2Nic`: **`cellularNic.pdcpMux.isNR` is now `cellularNic.ip2nic.isNr`**,
spelled like the same flag on `LteMacUe`, `LtePhyUe` and `HandoverController`.
Configurations that set it need to be updated. `BaseStationStatsCollector` also
lost its `pdcpModule` parameter, which was unread and pointed at a module the
v1.5.0 PDCP flattening deleted.

### Other

- **RLC statistics on NR bearers**: the NR RLC entities did not emit the
  per-bearer delay and throughput statistics that their LTE counterparts do, so
  those results were empty in NR simulations from the moment the NR RLC became
  the default on NR bearers. They are emitted now. `NrRlcAmRxEntity` also emits
  `rxWindowOccupation`, which was declared but never emitted; the NR UM
  transmitter's `requestedPDUSize`/`sentPDUSize` statistics were renamed to
  `requestedPduSize`/`sentPduSize`, and it gained the
  `receivedPacketFromUpperLayer`/`sentPacketToLowerLayer` counters.

- **LteDummyChannelModel made usable**: the class had no NED type (so it could
  not be instantiated) and hardcoded error rates. It now has one, with `per` /
  `perDl` / `perUl` / `perD2D` and `harqReduction` parameters -- the
  per-direction rates volatile, so a coverage loss can be scripted as a
  function of time -- turning it into a controlled loss source for protocol
  validation: with `harqReduction = 1` the residual loss RLC sees is exactly
  `per^(maxHarqRtx+1)`. It also reports SINR/RSRP on every band; the
  single-element vector it used to return broke the AMC.

- **MEC RNI**: `PacketFlowObserver` now also tracks NR SO PDUs, which carry no
  per-PDU RLC sequence number, by keying the per-SDU tracking on the PDCP
  sequence number instead. The reported delay is exact for the common
  unsegmented case; an SDU segmented across several MAC PDUs is accounted as
  delivered on the acknowledgement of its first segment.

- **D2D**: D2D bearers run on the NR RLC as well; draining of the mode-switch
  holding buffer now takes place in the owning entity's context.

- **Module references**: the RLC-to-RRC and RRC-to-Ip2Nic lookups became NED
  module-path parameters (`RlcMux.bearerManagementModule`,
  `BearerManagement.ip2nicModule`), continuing the `ModuleRefByPar` conversion.

- **Simulations**: `nr/standalone` gained the `VoIP-DL-AM`, `VoIP-DL-AM-Lossy`,
  `VoIP-UL-AM`, `VoIP-DL-UM-NR` and `VoIP-UL-UM-NR` configurations, and
  `lte/demo` the `VoIP-AM` configuration, exercising the AM and the NR RLC
  paths.

- **Fingerprint tests**: the five new configurations above were added to the
  suite, together with the RLC validation scenarios of `simulations/nr/rlc`
  and `simulations/lte/rlc` and the `VoIP-AM-Handover` configuration of
  `lte/test_handover` (157 configurations in total), and the rows were
  re-recorded for the NR RLC default and the statistics changes.

- **Documentation**: the RLC entity documentation comments were retargeted at
  the compound modules that actually bind them -- several still referred to
  per-side `rlcUm{Tx,Rx}EntityModuleType` parameters, which v1.5.1 replaced
  with selection on the per-bearer compound -- and the `RlcUmEntityBase` /
  `RlcAmEntityBase` comments now name both of their concrete subclasses.

- **Source housekeeping**: file headers were brought in line -- the contributed
  NR RLC sources now carry the standard Simu5G header naming their author
  instead of an LGPL blurb, files that had no header got one, and new files
  that had inherited the header of the file they were derived from now name
  their actual author. The redundant `@class` line was dropped from the C++
  class comments, and `IRlcAmEntities.ned` was split into `IRlcAmTxEntity.ned`
  and `IRlcAmRxEntity.ned`, one interface per file. The interfaces themselves,
  and all type names, are unchanged.


## v1.5.2 (2026-07-30)

This release corrects the names of the per-bearer PDCP and RLC entity modules
that v1.5.0 and v1.5.1 introduced, before more code comes to depend on them. It
changes names only: no behavior changes, and no simulation results change. It
also refactors RlcMux.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and OMNeT++
6.1 through 6.4.

### PDCP and RLC entity module names made consistent

The PDCP entity modules and their module interfaces were renamed so that the
TX/RX role follows the layer name, as it does in RLC and in their own C++ base
classes (`PdcpTxEntityBase`, `PdcpRxEntityBase`):

      LteTxPdcpEntity  ->  LtePdcpTxEntity      ITxPdcpEntity  ->  IPdcpTxEntity
      LteRxPdcpEntity  ->  LtePdcpRxEntity      IRxPdcpEntity  ->  IPdcpRxEntity
      NrTxPdcpEntity   ->  NrPdcpTxEntity
      NrRxPdcpEntity   ->  NrPdcpRxEntity

The per-bearer compound modules were restructured so that an explicit LTE
concrete type stands beside the NR one, instead of the base type doubling as the
LTE type. `PdcpEntity`, `RlcUmEntity` and `RlcAmEntity` became `PdcpEntityBase`,
`RlcUmEntityBase` and `RlcAmEntityBase`, which bind no entity types and are
therefore not instantiable on their own; the instantiable types are their
subclasses, which bind their two sides with `tx.typename`/`rx.typename`:

      PdcpEntity   ->  PdcpEntityBase   + new LtePdcpEntity
      RlcUmEntity  ->  RlcUmEntityBase  + new LteRlcUmEntity
      RlcAmEntity  ->  RlcAmEntityBase  + new LteRlcAmEntity

`NrPdcpEntity` is now a subclass of `PdcpEntityBase`. A mixed entity (e.g. an
EN-DC master eNB, which runs an NR TX side with an LTE RX side) still overrides
just `tx.typename` or `rx.typename`.

`BearerManagement`'s parameters that select the RLC entity types were renamed so
that the LTE ones are marked as explicitly as their coming NR counterparts:
`rlcUmEntityModuleType` -> `lteRlcUmEntityModuleType` and
`rlcAmEntityModuleType` -> `lteRlcAmEntityModuleType`. Its
`pdcpEntityModuleType` parameter keeps its name -- it is a single per-node
selector, and it holds an NR type at every gNB -- and now defaults to
`LtePdcpEntity`. `RlcTmEntity` and `rlcTmEntityModuleType` are unchanged: TM is
transparent and identical for both RATs, so it has a single entity type.

Configurations that name any of these NED types explicitly need to be updated.

### RlcMux refactoring

`RlcMux` now maps DRBs to gate indices, not RX entity pointers. Its internal
table now holds the index of the `toRxEntity` gate serving each DRB instead of a
pointer to the RX entity, so PDU dispatch is plain multiplexing: `send()` on the
gate index, with no entity involved. It used to make a round trip -- look up the
entity, then ask it for its gate and walk back to our own gate.


## v1.5.1 (2026-07-28)

This release continues the architectural overhaul of Simu5G, focusing on the
PDCP and RLC layers: per-bearer protocol entities are now packaged into
compound modules, DRBs are established as bidirectional (duplex) bearers, and
the Dual Connectivity split-bearer data path was restructured.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and OMNeT++
6.1 through 6.4.

### Per-bearer PDCP and RLC compound entity modules

v1.5.0 transformed the PDCP and RLC layers into dynamically created per-bearer
TX/RX entity modules. This release packages the two sides of each bearer into
one compound module per bearer, following the 3GPP model of one PDCP/RLC
entity per bearer (for RLC AM explicitly with a transmitting and a receiving
side):

- **RLC**: Each bearer's TX and RX entities now live in an `RlcTmEntity`,
  `RlcUmEntity` or `RlcAmEntity` compound module. In AM, the internal control
  paths are now explicit gate connections between the RX and TX submodules,
  replacing C++ registry-lookup calls between the two simple modules:
  `feedbackOut` -> `feedbackIn` carries the STATUS PDUs received from the peer
  into the TX side's ARQ, and `statusOut` -> `statusIn` hands the locally
  generated status reports to the TX side for transmission.

- **PDCP**: Each bearer's TX and RX entities now live in a `PdcpEntity`
  compound module. Variants are subclasses overriding the entity typenames
  (`NrPdcpEntity`); a mixed entity (e.g. an EN-DC master eNB, which runs an NR
  TX side with an LTE RX side) overrides just `tx.typename` or `rx.typename`.

- **PdcpRelayEntity**: At a Dual Connectivity secondary node, which only
  tunnels already-processed PDUs between the master (over X2) and its own RLC,
  the two per-bearer bypass modules were packaged into a `PdcpRelayEntity`
  compound module, which stands in place of the bearer's PDCP entity;
  `BypassTxPdcpEntity`/`BypassRxPdcpEntity` were renamed to
  `PdcpDownlinkRelay`/`PdcpUplinkRelay`.

- New module interfaces (`ITxPdcpEntity`, `IRxPdcpEntity`, `IRlcTxEntity`,
  `IRlcRxEntity`, `IRlcAmTxEntity`, `IRlcAmRxEntity`) make the entity
  implementations replaceable: every compound binds its two sides with the
  standard `tx.typename`/`rx.typename` submodule typename assignment, which a
  configuration or a subclass of the compound can override. The ten per-side
  entity-type parameters of `BearerManagement` were consolidated into five
  per-compound ones (`pdcpEntityModuleType`, `pdcpRelayEntityModuleType`,
  `rlcTm/Um/AmEntityModuleType`).

### DRBs established as duplex (bidirectional) bearers

Per TS 38.331, a DRB is bidirectional; Simu5G so far established each
direction as an independent unidirectional bearer with its own
locally-assigned DRB id. RLC AM fundamentally needs the reverse path of the
same bearer for its STATUS PDUs, which the old model could only provide via
on-demand reverse entities created from inside packet processing. Now:

- `Binder::establishDataConnection()` (renamed from
  `establishUnidirectionalDataConnection()`) creates both directions of a
  unicast bearer at once; multicast bearers remain unidirectional.

- DRB ids are allocated by the `Binder` with a counter per node pair, so the
  two ends of a bearer see the same DRB id, and DRB ids are peer-scoped
  (per-UE identities, as in the spec) rather than node-unique.

- Reverse application traffic resolves to the reverse leg of the existing
  bearer instead of allocating a second bearer.

This may change results in simulations where request and response flows
between the same node pair previously used two separate bearers: they now
share one duplex bearer, which changes logical channel ids and can change
scheduling order under contention.

### Dual Connectivity split-bearer data path restructured

A DC split bearer is one PDCP entity -- one sequence number space -- whose
PDUs are steered per-packet across two RLC legs. The `PdcpEntity` compound now
reflects this: its lower boundary is a `legOut[]`/`legIn[]` gate vector. A
plain bearer has one leg, and the TX/RX entities connect straight to it; a
split bearer routes the TX side through a `DcPdcpLegSplitter` (per-PDU leg
dispatch, per-leg DC id mapping and statistics) and merges both legs through a
`PdcpLegJoiner` into the single RX entity, whose one reordering window
restores sequence order across the legs. The per-packet leg steering policy
itself remains in `TechnologyDecision`; the splitter only executes it.

### MAC prepared for NR RLC framing

The MAC and the schedulers can now accommodate an RLC that emits one SDU or
segment per PDU without concatenation (the NR model of TS 38.322), in addition
to LTE's single concatenated PDU per grant: for such flows, the schedulers
plan one PDU per SDU/segment to fill the grant, the MAC issues one SDU request
per planned PDU and multiplexes them into the MAC PDU, and exact per-PDU RLC
header sizes are computed (octet-aligned, per SN length and segment state).
This is inert by default (`soFraming=false` keeps the LTE path) and is
groundwork for an upcoming standards-compliant NR RLC implementation.

### Beacon emission control at the eNB/gNB

- Beacon broadcasting was decoupled from `enableHandover`: the new
  `enableBeacons` parameter (default: `enableHandover`) controls it, so that
  radio link monitoring can later work without handover enabled.
  `enableHandover=true` now requires beacons to actually flow.

- A non-positive `beaconInterval` is now an initialization error instead of
  silently disabling beacons; beacons are switched off with
  `enableBeacons=false`.

### Module architecture improvements

- **isNr as parameter**: `LteMacUe`, `LtePhyUe` and `LteDlFeedbackGenerator`
  no longer determine whether they are the NR leg of the UE by string-matching
  their own module name ("nrMac", "nrPhy", "nrDlFbGen"); they now have a
  `bool isNr` parameter, set by `NrNicUe`.

- **Parametrized module references**: Hardcoded `getSubmodule()` walks inside
  the NIC were replaced with NED module-path parameters (11 new parameters
  across `BearerManagement`, `HandoverController`, `DcMux`, `LteMacEnb` and
  `TechnologyDecision`), and foreign-node lookups now go through `Binder`
  helper methods.

- **IHandoverPacketHolder**: The `hoManagerOut` gate was added to the module
  interface, so that custom holder implementations can be substituted
  (contributed by Mohamed Seliem).

### Bug fixes

- **Crash on interleaved Dual Connectivity leg handovers**: Fixed a
  long-standing crash (also present in v1.4.3..v1.4.5) triggered when the LTE
  leg of an NR UE hands over while its NR leg is detached: per-UE state
  provisioned at the old master's secondary gNB was left orphaned, and
  re-establishment collided with the leftovers when the UE later returned.
  Handover cleanup now also covers the old serving node's secondary. In
  addition, PDCP entity teardown at NR UEs is now keyed by peer node, so an
  NR-leg detach no longer deletes the LTE leg's entities as well.

- **MAC**: `macSduRequest()` no longer underflows when the scheduler allocates
  a grant smaller than the MAC header, which surfaced as a misleading
  "configured queueSize too low" error with many DRBs under `QOS_PF`
  contention (contributed by Mohamed Seliem).

- **NrPhyUe**: D2D DATA frames arriving while the UE is detached during
  handover are now dropped, as `LtePhyUeD2D` already did, instead of crashing
  on already-deleted HARQ buffers.

- **HandoverController**: Removed a redundant second detach/attach of the D2D
  direction on the AMC during NR UE handover.

- **LtePhyEnb**: Corrected copy-pasted class names in `requestFeedback()`
  error messages.

### Other

- **Fingerprint tests**: The simulation-time intervals of configurations
  involving events like handover or D2D mode switching were extended so that
  the fingerprint window actually covers those events, and fingerprints were
  re-recorded for the architectural changes above.


## v1.5.0 (2026-07-13)

This release continues the architectural overhaul of Simu5G. Major themes
include consolidating Control Plane functions under the RRC module, adding QoS
support via DRBs and the SDAP protocol, restructuring Ip2Nic and other modules
for cleaner architecture, and improving type safety throughout the codebase.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and OMNeT++
6.1 through 6.4.

### More explicit Control Plane modeling

Continuing the direction set in v1.4.3, code fragments that implement pieces of
the 3GPP Control Plane have been identified throughout the codebase and collected
under the `Rrc` module. `Rrc` is now a compound module with the following
submodules:

- **BearerManagement**: The former simple `Rrc` module, renamed and extended.
  It now owns the lifecycle (creation, deletion, lookup) of all PDCP and RLC
  entities. Previously, entity management was scattered across the monolithic
  PDCP module and the `LteRlcUm`/`LteRlcAm` modules.

- **Registration**: Node registration and deregistration logic, previously
  embedded in `Ip2Nic`, was moved here.

- **HandoverController**: Handover decision and execution logic was extracted
  from `LtePhyUe` into this new module. This is architecturally more correct,
  as handover is an RRC function, not PHY. The internal "handover packet"
  misnomer was corrected to "beacon" (`HANDOVERPKT` -> `BEACONPKT`,
  `broadcastMessageInterval` -> `beaconInterval`). Several parameters were
  exposed as NED parameters (`hysteresisFactor`, `handoverDetachmentTime`,
  `isNr`).

- **D2DModeController**: D2D mode selection was moved here from the former
  `stack/d2dModeSelection/` directory, and D2D peer tracking from
  `LteRlcUmD2D`.

### QoS support: SDAP, DRBs and per-bearer PDCP/RLC entities

QoS (Quality of Service) support was added through Data Radio Bearers (DRBs)
and the SDAP (Service Data Adaptation Protocol) layer, which is part of the 5G
NR protocol stack. The code is based on a contribution by Mohamed Seliem
(University College Cork); see releases v1.4.1-sdap and v1.4.1-sdap-2 for
details. In this release, the code was substantially reworked and integrated
into the main codebase.

In accordance with the 3GPP architecture, the PDCP and RLC layers were
transformed so that they purely consist of per-DRB entities, created and
configured by `BearerManagement` (RRC). Each DRB has dedicated PDCP TX/RX and
RLC TX/RX entity modules, wired directly to each other via per-bearer gate
connections.

Details:

- **SDAP protocol layer**: An SDAP implementation was added, providing
  QFI-to-DRB routing with a JSON-configured `DrbTable`. The SDAP layer is
  optional in NR NICs (enabled via `hasSdap=true`).

- **QFI propagation via GTP-U**: QFI is set by the application via DSCP,
  picked up by `TrafficFlowFilter`/UPF, carried in the GTP-U protocol header
  (mirroring the 3GPP PDU Session Container extension header), and extracted
  by the gNB for SDAP routing.

- **QoS-aware proportional fairness scheduler**: A `QoSAwareScheduler` was
  added to MAC, supporting QFI-based scheduling with configurable weight
  constants. Enable with `LteMacEnb.schedulingDisciplineDl/Ul = "QOS_PF"`.

- **DRB configuration in JSON**: DRB configuration is split between SDAP
  (`sdap.drbConfig` for QFI-to-DRB routing) and MAC (`mac.drbQosConfig` for
  QoS scheduler parameters), both in JSON format.

- **Non-IP PDU session support**: SDAP was generalized for non-IP PDU session
  types, with `PduSessionType` enum and `upperProtocol` in DRB configuration.

- **PDCP refactored into per-bearer entities**: The former monolithic PDCP
  module (which had six subclass variants for LTE/NR × UE/eNB/D2D) was
  replaced with per-bearer `PdcpTxEntity` and `PdcpRxEntity` modules, plus
  `PdcpMux` for upper-layer routing and `DcMux` for Dual Connectivity X2
  forwarding. Bypass entities handle the DC secondary leg. Entities communicate
  via OMNeT++ gates, not C++ method calls.

- **RLC refactored into per-bearer entities**: The former `LteRlc` compound
  module (containing `LteRlcUm`/`LteRlcUmD2D`, `LteRlcAm`, `LteRlcTm`) was
  replaced with per-bearer TX/RX entity modules for all three RLC modes (UM,
  AM, TM), plus `RlcMux` for MAC↔entity routing.

- **PDCP↔RLC directly wired**: PDCP and RLC entities are connected directly
  via per-bearer gates. All submodules now reside directly at NIC level -- the
  former `PdcpLayer` and `LteRlc` compound modules no longer exist.

- **Example simulations**: `simulations/nr/standalone_drb/` with
  multi-UE, multi-QFI configurations.

### Ip2Nic decomposed, further module architecture improvements

The `Ip2Nic` module, which had accumulated various unrelated responsibilities
over time, was decomposed. Several code fragments were factored out into
separate modules:

- **`analyzePacket()` moved to Ip2Nic from PDCP**: Packet classification
  (filling `FlowControlInfo` tags) was moved to where it logically belongs --
  at the IP-to-NIC boundary. The `IpFlowInd` tag was eliminated. RLC type NED
  parameters (`conversationalRlc`, etc.) also moved from PDCP to `Ip2Nic`.

- **HandoverPacketHolderUe/Enb**: Handover packet buffering was factored out
  of `Ip2Nic` into separate modules. X2 tunneled packets are now received via
  gates instead of C++ method calls.

- **TechnologyDecision**: Dual Connectivity technology selection logic was
  extracted into a separate, configurable module that uses NED expressions.

Further module architecture improvements:

- **MAC turned into compound module**: MAC is now a compound module with `AMC`
  and DL/UL `Scheduler` as proper `cSimpleModule` submodules (previously
  created via `new` in C++). They perform their own staged initialization.

- **UPF and PgwStandard** now derive from INET's `ApplicationLayerNodeBase`.

- **PacketFlowObserver refactored to use OMNeT++ signals**: Direct C++ calls
  from PDCP, RLC, and MAC into `PacketFlowObserver` were replaced with
  OMNeT++ signals, fully decoupling the observer from protocol modules.

- Replaced method-call-based packet passing with gate connections in several
  places: `LteHandoverManager`, `DualConnectivityManager`, `Ip2Nic` (X2 path).

### Type safety improvements

- **Strong typedefs**: `SIMU5G_STRONG_TYPEDEF` macro applied to `MacNodeId`,
  `DrbId`, `LogicalCid`, and `Qfi`, preventing accidental mixing of ID types.

- **Direction enum**: `LteControlInfo.direction` changed from `unsigned short`
  to a proper `Direction` enum.

- **C++ types extracted**: Types previously defined in `LteCommon.msg` were
  moved into a dedicated `LteTypes.h` header.

- **ROHC header**: PDCP header compression now uses a proper ROHC header
  representation instead of simply truncating the IP header.

- `FlowControlInfo`: `lcid` field renamed to `drbId`.

### Naming and layout cleanup

- Gate renames throughout the NIC for clarity and consistency:
  `MAC_to_RLC`/`RLC_to_MAC` -> `upperLayerIn`/`upperLayerOut` and
  `macIn`/`macOut`; `MAC_to_PHY`/`PHY_to_MAC` -> `phyOut`/`phyIn`;
  `filterGate` -> `dnPppg`. Several `inout` gates split into separate `input`
  + `output` gates.

- Submodule renames: `pdcpUpperMux` -> `pdcpMux`, `rlcLowerMux` -> `rlcMux`,
  `pppIf` -> `dpPpp` (in UPF/PGW).

- Module renames: `DualConnectivityManager` -> `DcX2Forwarder`,
  `LteHandoverManager` -> `HandoverX2Forwarder`.

- Improved NED layout of NIC internals for better visualization in Qtenv:
  data-path modules arranged vertically, control-plane modules on the left
  edge, dynamically created PDCP/RLC entities positioned between muxes.

### Bug fixes

- `LteSchedulerEnb`: Fixed multi-UE starvation in multi-DRB scheduling.

### Other

- Added `tilx` fingerprints (resistant to module renames) to the fingerprint
  test suite. Fingerprint test coverage for MEC simulations improved.

- `SplitBearersTable` turned into `std::ordered_map`.


## v1.4.5 (2026-07-09)

This release is a collection of bug fixes to the physical-layer error model
(CQI and BLER computation), the MAC layer, and the uplink scheduler. Several of
these fixes change simulation results for the affected configurations.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and OMNeT++
6.1 through 6.4.

### PHY error model fixes

- **BLER table indexing**: `GetBLER_TU()`/`GetBLER_AWGN()` indexed the CQI/BLER
  tables one row too low, making throughput results slightly optimistic.

- **CQI boundary condition**: An SNR exactly at the minimum (`minSnr`, -14 dB)
  wrongly yielded the maximum CQI 15 instead of CQI 0, scheduling a noise-floor
  UE at the highest MCS.

- **CQI 0 handling**: `LteRealisticChannelModel::error()` no longer treats CQI 0
  (a valid "channel unusable" value, e.g. just after handover) as a fatal error;
  the packet is simply dropped.

### MAC and scheduler fixes

- **HARQ process count**: The `harqProcesses` NED parameter (whose NR default is
  5) was ignored by the C++ code, which used a hardcoded value of 8. The code now
  honors the parameter, so NR uses 5 HARQ processes as v1.4.4 already intended.
  Contributed by Esteban Egea Lopez (Universidad Politécnica de Cartagena).

- **RAC grant sizing**: A UE completing RACH on a poor uplink channel could get a
  grant too small to even carry a Buffer Status Report, leaving it unable to
  report its buffer and re-RACHing forever. Grants are now sized to at least 56 B.

### Other fixes

- **PacketFlowObserverEnb**: An unknown grant ID on an uplink MAC PDU (normal
  during handover) now logs a warning instead of throwing a fatal error.

- **PacketFlowObserver**: BSR-only MAC PDUs (no RLC SDUs) are now tolerated
  instead of triggering a fatal error.

- **AmcPilotAuto**: Using it with a D2D direction now fails with a clear error
  message; scenarios with D2D should set `amcMode="D2D"`.


## v1.4.4 (2026-05-24)

This release contains bug fixes and improvements, including more realistic MAC
layer modeling and several MEC fixes.

Tested with INET-4.5.4 and OMNeT++ 6.3, compatible with INET-4.6.0 and OMNeT++
6.1 through 6.4.

### MAC improvements

- **RACH preamble collision modeling**: UEs now pick a random preamble index
  when sending Random Access Channel (RAC) requests. The eNB detects collisions
  when multiple UEs choose the same preamble in a TTI, causing all colliding
  requests to fail. Failed UEs exercise the existing backoff/retry path. A new
  NED parameter `numPreambles` (default 64) controls the preamble pool size.
  While this is an abstraction of the real multi-step RACH procedure, it
  faithfully captures preamble contention (the primary source of access
  failures) with minimal additional model complexity.

- **NR MAC timer defaults adjusted**: `raResponseWindow` changed from 3 to 20,
  `retxBsrTimer` from 40 to 320. The original values were the LTE defaults, too
  aggressive for NR's finer timing granularity. Also adjusted `maxRacAttempts`
  (10) and `racBackoffMax` (20) for both LTE and NR.

- **Default HARQ processes for NR changed to 5** (from 8), reflecting the
  asynchronous nature of NR HARQ.

- **RAC/BSR timer parameters are now configurable from NED** (previously
  hardcoded).

### Bug fixes

- **Ip2Nic**: Fixed issue #302 -- packets arriving at the old gNB just after a
  handover are now forwarded to the new gNB over X2, instead of causing an error.

- **Ip2Nic**: Fixed fallback to NR node ID when a UE has no LTE ID, which is
  necessary for handling NR-only UEs.

- **MAC**: Fixed ASSERT failure on D2D mode switching (`SinglePair-modeSwitching`
  scenario). When switching from DM to IM mode, the MAC connection structure is
  now preserved with empty buffers instead of being destroyed, so that switching
  back to DM mode works correctly.

- **GtpUserX2**: Fixed `GtpUserMsg` chunk length to 8B, consistent with `GtpUser`.

- **MecOrchestrator**: Fixed `contextIdCounter` never being incremented, causing
  every MEC app to overwrite the previous map entry at key 0.

- **MecOrchestrator**: Fixed missing return after a failure path that caused an
  end-iterator dereference.

- **MecAppBase**: Fixed undisposed `HttpMessageStatus` objects on destruction.

- **MecResponseApp, MecRTVideoStreamingReceiver**: Fixed missing `localUePort`
  parameter that was inadvertently removed during earlier refactoring.

- **RniService**: Fixed incomplete CamelCase renaming that caused the service to
  not be found in the registry.

- **MEC**: Fixed uninitialized variables that caused non-deterministic fingerprint
  failures in debug builds.

### Other changes

- **Binder**: `getNextHop()` renamed to `getServingNodeOrSelf()` for clarity.

- **UDP error handling**: Refactored several application modules (including
  UeWarningAlertApp, UeRnisTestApp, UeRequestApp, and others) to use
  `UdpSocket::ICallback`, fixing errors when receiving ICMP "destination
  unreachable" indications. MEC apps now also properly close their UDP sockets.

- **Copyright headers adjusted**: Replaced generic "Authors" lines with precise
  copyright lines and added SimuLTE copyright attribution to files derived from
  SimuLTE.

- **INET 4.6 compatibility**: Added `checksumMode` parameter to emulation
  examples alongside the existing `crcMode` for backward compatibility.

- **TrafficLightController**: Made backward compatible with OMNeT++ 6.1.


## v1.4.3 (2026-02-18)

This release represents a major milestone in the complete overhaul of the Simu5G
codebase to make it architecturally more compliant with the 3GPP
specifications, modernize the code, and adopt the best practices of the INET
Framework on which it is based. The goal is to pave the way for a clean
implementation of new protocol features such as TSN support.

Tested with INET-4.5.4 and OMNeT++ 6.3, updated for INET-4.6.0 compatibility.

Key achievements in this release:

- **More explicit Control Plane modeling**: Simu5G is advertised as a User Plane
  simulator, but since it was also used to model dynamic scenarios such as
  handovers, it always contained elements of the Control Plane distributed across
  various modules. The new direction is to make these elements more explicit and
  centralized, such as creating dedicated RRC (Radio Resource Control) and
  Session Management Function (SMF) implementations. It is an explicit non-goal
  to simulate Control Plane messaging -- its functionality will be implemented
  with C++ method calls across modules. Thus, Simu5G remains a User Plane
  simulator, but with the possibility to more faithfully model dynamic
  scenarios with heavy Control Plane involvement. While this goal is not fully
  realized in this release, many changes point into that direction.

- **Control info refactoring**: Cleaned up `UserControlInfo` and
  `FlowControlInfo` by removing 5+ unused fields and splitting out smaller,
  focused tags. For example, IPv4 addresses, only used between `Ip2Nic` and PDCP,
  have been factored out into an `IpFlowInd` tag. This improves modularity,
  reduces coupling between protocol layers, and makes the code easier to
  maintain and extend.

- **Added vital missing fields to PDCP and MAC headers**: Protocol layers now
  use proper header fields instead of "tunnelling" information via
  `UserControlInfo` and `FlowControlInfo` packet tags that would not exist in a
  real implementation. For example, PDCP sequence numbers are now carried in
  PDCP headers, and LCIDs are stored in MAC PDU subheaders. This makes the
  simulation more realistic and packet contents more inspectable in Qtenv.

- **Explicit setup of logical connections instead of on-the-fly discovery**:
  This is a key architectural change, which also largely motivated the
  previous items. In previous iterations of Simu5G, data structures associated
  with logical connections / bearers were created in each protocol layer as they
  encountered packets that belonged to new connections. Moreover, part of the
  connection state was carried along by the packets in `FlowControlInfo` tags
  instead of stored inside the protocol. While this modeling approach still
  allowed for faithful simulation of the traffic while keeping the
  implementation simple, it has become a roadblock for implementing complex
  dynamic scenarios where connections come and go. In this iteration,
  centralized session and bearer management (SMF-like functionality) was added
  to the `Binder` module, and RRC modules were added to NICs to carry out local
  configuration. This brings the architecture closer to the 3GPP control/user
  plane separation, making it easier to implement features like handovers
  correctly. This is work in progress: SMF is still part of `Binder` and not a
  separate module, and connection setup is still triggered by the first packet
  of the connection hitting PDCP on the way out. However, moving the SMF code
  into its own module will be trivial, and the single `Binder` method call in
  PDCP can now be easily replaced with static configuration or with calls from a
  more detailed Control Plane implementation.

- **Removed incomplete MIMO support**: Removed MIMO-related code and parameters.
  The existing MIMO code was incomplete (e.g., PMI values were computed but
  never used). Removing it simplifies the codebase and model parameterization,
  and avoids confusion about capabilities. MIMO support will be added in a future
  release, with a different approach.

- **Initialization cleanup**: Reorganized module initialization into well-defined,
  Simu5G-specific init stages. This eliminates hidden cross-module dependencies,
  makes the initialization order explicit and verifiable, and prevents subtle bugs
  caused by modules accessing uninitialized data in other modules.

Further notable changes:

- In UE models, `masterId` and `nrMasterId` were renamed to `servingNodeId` and
  `nrServingNodeId`. The old names were confusing because "Master" has a
  specific meaning in Dual Connectivity (Master eNB vs Secondary gNB), unrelated
  to the UE's serving node.

- In UE models, the `macCellId`, `nrMacCellId` parameters were removed. In
  practice, the code already used the serving node ID as cell ID.

- `macNodeId` assignment was moved to NED, and now it is based on the new
  `simu5g_seq()` NED function that generates an integer sequence. This replaces
  the earlier approach where node IDs were assigned by `Ip2Nic` during
  initialization, and stored back into the module parameters for other modules to
  use.

- `LteRlcPduNewData` and `LteRlcSdu` packet chunks were converted to packet
  tags, as they represent internal metadata rather than actual protocol data.

- In the C++ code, merged the `ENODEB` and `GNODEB` node type enum values into a
  single `NODEB` value, with a separate `isNr` flag where needed. This change
  simplified a large number of "if" conditions throughout the codebase.

To port your existing Simu5G simulations to this version, apply the following
changes to the ini files:

- Change `masterId` to `servingNodeId` (and `nrMasterId` to `nrServingNodeId`),
  unless it refers to the Master/Secondary distinction in a Dual Connectivity
  setup.

- Remove `macCellId` and `nrMacCellId` parameter assignments for UE modules.

- Delete ini entries that set the following removed MIMO-related parameters:
  `numRus`, `ruRange`, `ruStartingAngle`, `ruTxPower`, `antennaCws`,
  `muMimo`, `pmiWeight`, `lambdaMinTh`, `lambdaMaxTh`, `lambdaRatioTh`,
  `feedbackGeneratorType`.

- For `initialTxMode`, the following values are no longer valid:
  `SINGLE_ANTENNA_PORT5`, `OL_SPATIAL_MULTIPLEXING`, `CL_SPATIAL_MULTIPLEXING`,
  `MULTI_USER`. Remove the parameter assigment to use the default.

There are many more changes that potentially affect existing simulations, and
projects extending, or built on top of, Simu5G. They cannot all be covered here
in detail - see the git history for details.


## v1.4.2 (2025-11-27)

This is primarily a bugfix release.

- Pdcp: Fixed Dual Connectivity bug where separate PDCP entities were
  incorrectly created for LTE and NR legs of a Split Bearer instead of using a
  single shared entity. This fix breaks RLC-UM packet loss statistics which
  (incorrectly) inferred packet loss from PDCP sequence numbers.

- RlcUm: Removed packet loss statistics that incorrectly relied on PDCP sequence
  numbers (PDCP sequences are not contiguous in Dual Connectivity setups)

- PacketFlowManager: Renamed to PacketFlowObserver, updated NED documentation.

- Statistics collection refined, e.g. remove recording "sum" and/or "mean" where
  it does not make sense; use new "rateavg" filter for computing average
  throughput.

- Binder: New utility functions: isGNodeB(), getUeNodeId().

- Apps: Added sequence numbers to VoIP and VoD packet names, to facilitate
  tracing with Qtenv.

- NED documentation: Added content to simu5g-index.ned including version number
  and WHATSNEW.


## v1.4.1-sdap-2 (2026-03-03)

This release improves on the simu5g-1.4.1-sdap release that added SDAP (Service
Data Adaptation Protocol) layer support to Simu5G. Contributed by Andras Varga
(OMNeT++ Core Team).

The most important changes:

- New simulations that exercise the code more: Multi-UE, multi-app, multi-QFI
  configurations were added into `omnetpp_drb.ini` under `nr/standalone`. Based
  on the Simu5G#294 bug report by Jonathan "Toaaster" Ebert.

- Fixed QFI propagation: QFI was originally added to packets by the application
  (`VoipSender`) as a packet tag (`QfiTag`). However, this tag did not make it to
  UPF, because it was already stripped by the local PPP interface on
  transmission. This mechanism was replaced by the VoipSender app setting DSCP
  on the packet, which UPF now interprets as QFI (simplified PDR matching). From
  then on, QFI is now carried through the GTP-U tunnel in the GTP header
  (mirroring the real 5G PDU Session Container extension header), instead of
  relying on QoS tags that were being stripped by PPP. The gNB extracts QFI from
  the GTP-U header to restore QoS tags for SDAP routing.

- DRB configuration changes: The DRB configuration is now split between SDAP and
  MAC layers, each only knowing as much as they need for their operation.
  QFI-to-DRB routing configuration went into `sdap.drbConfig`, while QoS
  parameters for the scheduler (GBR, delay budget, PER, priority) went into
  `mac.drbQosConfig`. Moreover, DRB configuration is now specified in JSON,
  replacing the previous text file-based configuration.

- Fixed multi-UE DL starvation (fixes Simu5G#294): `MacDrbMultiplexer`
  incorrectly used LCID as the `nrRlc[]` array index, assuming LCID equals the
  DRB index. When multiple UEs shared the same DRB, only the first UE received
  data. Fixed by learning the LCID-to-gate mapping from RLC-to-MAC traffic.

- MEC fixes: There were several bug fixes in the MEC code, such as
  `MecOrchestrator` (contextId counter was never incremented), `MecOrchestrator`
  (missing return after failure path causing end-iterator dereference),
  `MecAppBase` (eliminate undisposed objects), fix uninitialized variables in
  various modules (fixing long-standing fingerprint failures of certain MEC
  simulations in debug mode).


## v1.4.1-sdap (2025-10-06)

Compatible with OMNeT++ 6.2.0 and INET 4.5.4.

This specialized branch release introduces SDAP protocol support, multiple DRBs
and advanced QoS capabilities to Simu5G for enhanced 5G network simulations.
Please note that future main releases may not include these features or may
incorporate them in a different form, as the primary development focus remains
on architectural refactoring and foundational improvements. The changes were
contributed by Mohamed Seliem (University College Cork), with improvements by
Andras Varga (OMNeT++ Core Team).

Reference paper: "QoS-Aware Proportional Fairness Scheduling for Multi-Flow 5G
UEs: A Smart Factory Perspective". Mohamed Seliem, Utz Roedig, Cormac Sreenan,
Dirk Pesch. IEEE MSWiM, 2025.

New Features:

- Added an SDAP protocol implementation with reflexive QoS capabilities (NrSdap
  and ReflectiveQosTable modules). Available using the NRUeSdap (UE) and
  gNodeBSdap (gNodeB) node types that contain the NRNicUeSdap and NRNicEnbSdap
  NIC types, respectively.

- DRB (Data Radio Bearer) support with multi-QFI/QoS handling for realistic 5G
  bearer management simulations. This feature is available using NRUeDrb (UE)
  and gNodeBDrb (gNodeB) node types that contain the NRNicUeDrb and NRNicEnbDrb
  NIC types, respectively. It can be configured using the numDrbs parameter.
  QFI-to-DRB mappings can be defined in a context file (see SDAP's
  qfiContextFile parameter) with 5QI parameters and QoS requirements.

- QoSAwareScheduler with QFI-based Proportional Fair scheduling using QfiContextManager.
  Enable QoS scheduling with LteMacEnb.schedulingDisciplineDl/Ul="QOS_PF".

- Better representation of compressed headers in PDCP. (Note that header compression is
  disabled by default; enable using PDCP's headerCompressedSize parameter.)

- New example simulations: simulations/nr/standalone/omnetpp_sdap.ini and omnetpp_drb.ini,
  each with Standalone, VoIP-DL, and VoIP-UL configurations demonstrating SDAP functionality
  and multi-DRB support with QoS-aware scheduling.


## v1.4.1 (2025-10-06)

This is a minor update that brings further refactoring of the C++ code for clarity,
improvements in the C++ interface of the Binder module, and some minor bug fixes.
These improvements were contributed by Andras Varga (OMNeT++ Core Team).

Notable changes:

- Binder: Partial rationalization of the C++ interface, via
  renaming/replacing/removing methods. See the git history for changes.

- Updated IP addresses in the IPv4 configuration files: use 10.x.x.x
  addresses for the Core Network, and 192.168.x.x addresses for external
  addresses

- Visual improvement: node IDs are now displayed over module icons

- In MEC, do not use module IDs for bgAppId, deviceAppId and other IDs, and do
  not encode module ID into module names. That practice made simulations brittle
  for regression testing via fingerprints.

- PDCP: Eliminated tweaking of srcId/destId in FlowControlInfo when sending
  downlink packets over the X2 link in a Dual-Connectivity setup.

- Various additional fixes and changes to improve code quality.


## v1.4.0 (2025-09-18)

Compatible with **OMNeT++ 6.2.0** and **INET 4.5.4**.

This release marks an important milestone in the ongoing transformation of
Simu5G. While not introducing behavioral changes, this intermediate release
focuses on restructuring the codebase to improve clarity, safety, and
maintainability. Major updates include a reorganized directory structure,
enforcing a consistent naming convention, making make packets more easily
inspectable, and refactoring of parts of the C++ code to pave the way for
changes in future versions. Although the release is not source-compatible with
previous versions, existing simulations will continue to work unchanged once
adjusted to follow the various rename operations. These improvements were
contributed by Andras Varga (OMNeT++ Core Team).

Renames:

- Sources are now under src/simu5g/ instead of just src/, so that C++ includes
  start with "simu5g/". This helps identifying Simu5G includes when Simu5G is
  used as a dependency of other projects.

- Some folders were moved inside the source tree to a more logical location. For
  example, the simu5g/nodes/mec/ subtree was promoted to simu5g/mec/.

- Several source folders were renamed to more closely follow the all-lowercase
  convention. For example, mec/UALCMP/ became mec/ualcmp/, and mec/MECPlatform
  became just mec/platform.

- Several classes were renamed to ensure that only the first letters of acronyms
  are uppercase. For example, MECHost became MecHost.

- Several parameters were renamed to enforce camelcase names. For example,
  bs_noise_figure became bsNoiseFigure, and fading_paths became numFadingPaths.
  If you have existing Simu5G simulations, review the ini files carefully and
  update the parameter assignments accordingly. (Caveat: Assignment lines that
  refer to the old names will be simply ignored by the simulation -- there is no
  error message for that!)

- The PdcpRrc modules were renamed to just Pdcp. Likewise, pdcpRrc submodules
  in NIC compound modules became pdcp.

Further refactoring:

- Several protocol header classes, while defined in msg files, contained heavy
  customization in C++ code, including the addition of new fields. Since the
  writing of those classes, the message compiler in OMNeT++ gained enough
  features so that most of the customizations were no longer needed, and the
  desired effect could be achieved in msg files only. This refactoring has the
  benefit of making packets more inspectable from Qtenv, and packet contents can
  now be serialized using parsimPack (useful for more thorough fingerprint
  tests).

- MacCid is a central data type that pairs an LCID with a nodeId to uniquely
  identify a logical channel. It used to be a packed integer, and now it was
  turned into a C++ class with separate fields for the node ID and LCID and with
  accessor methods, for increased type safety.

- carrierFrequency used to be a variable of the type double throughout the
  codebase. The type was changed to GHz (using INET's units.h) for increased
  type safety. This also helped identifying a bug in certain channel models
  (LteRealisticChannelModel, BackgroundCellChannelModel) where a double
  representing GHz instead of Hz was used in computing path loss, resulting
  in underestimated path loss values. [Correction from a later release: the
  "bug" was not one, and the change was reverted. The affected terms,
  20log10(40 pi d fc/3) in the RMa/SMa LOS path loss, take fc in GHz: they
  are the free-space term 20log10(4 pi d f/c) with the unit conversion
  folded into the constants, so evaluating them in Hz overstated the LOS
  path loss by 180 dB. The formulas were unreachable from the example
  simulations at the time, so no published result was affected.]

- Binder received several WATCHes for increased transparency in Qtenv, and
  an overhaul of a subset of its API and internal data structures.

- In the Pdcp modules, the unused EUTRAN_RRC_Sap port (and associated handling
  code) was removed.

- Refactoring of internals in several protocol modules, including MAC, PDCP and
  RLC implementations.

Build:

- Made the command line build consistent with the IDE build. src/Makefile is now
  generated/updated implicitly on every build, no need to type "make makefiles".

## v1.3.1 (2025-09-18)

This is a minor update for Simu5G-1.3.0. In addition to fixing regressions
in the previous release and making some cosmetic improvements, the main highlight
of this release is the revamp of the fingerprint test suite, which now provides
a more comprehensive safety net against future regressions. Changes in this
release were contributed by Andras Varga (OMNeT++ Core Team).

Changes:
- Example simulations: Marked abstract configs as such (abstract=true) in omnetpp.ini files
- FlowControlInfo's MacNodeId fields are now properly shown in Qtenv object inspectors
- Replaced EV_ERROR << lines with throwing cRuntimeError
- TrafficLightController: fixed startState NED parameter (also changed type from int to string)
- Fingerprints: CSV files merged into simulations.csv, added missing simulations,
  standardized on the set of fingerprints computed (tplx, ~tNl, sz), translated
  gen_runallexamples.py into Python and improved it

Fix regressions in v1.3.0:
- MECResponseApp: fixed wrong @class annotation
- BackgroundScheduler: fix "binder_ not initialized" error
- MecRequestForegroundApp, MecRequestBackgroundGeneratorApp: add back lost parameter defaults
- BackgroundCellTrafficManager: fix "Not implemented" thrown from getBackloggedUeBytesPerBlock()
- tutorials/nr/omnetpp.ini: fix missing unit for txPower parameter (dBm)

## v1.3.0 (2025-02-06)

- Compatible with **OMNeT++ 6.1.0** and **INET 4.5.4**
- New modules: MultiUEMECApp, MecRnisTestApp, UeRnisTestApp
- Added NED documentation for modules
- Increased reusability of modules via changes such as replacing hardcoded module
  paths in the C++ code with NED parameters (binderModule, macModule, etc.), and
  elimination of ancestorPar() calls by introducing local parameters instead. *
- Other NED adjustments, such as removal of unused NED parameters and splitting
  NED files to have one module per file. See doc/NED-changes.txt for details. *
- Extensive C++ modernization, and adaption of more OMNeT++ best practices. *
- Various bug fixes.
- Changes marked with an asterisk were contributed by Andras Varga (OMNeT++ Core
  Team).

## v1.2.3 (2025-01-10)

- Added support for **OMNeT++ 6.1.0** and **INET 4.5.4**.

## v1.2.2 (2023-04-19)

- Compatible with **OMNeT++ 6.0.1** and **INET 4.5**.
- Tested on Ubuntu 22.04 and macOS Ventura.

## v1.2.1 (2022-07-19)

- Compatible with **OMNeT++ 6.0** and **INET 4.4.0**.
- Tested on Ubuntu 20.04.
- Modifications to support the latest versions of OMNeT++ 6.0 and INET v4.4.0.
- Refactoring of simulation and emulation folders.
- Various bug fixes.

## v1.2.0 (2021-08-30)

- Compatible with **OMNeT++ 6.0 (pre10 and pre11)** and **INET 4.3.2**.
- Tested on Ubuntu 16.04, 18.04, 20.04, macOS Catalina, and Windows 7.
- Added modelling of **ETSI MEC** entities.
- Support for **real-time emulation capabilities** (Linux OS only).
- Modelling of background cells and background UEs for **larger scale** simulations and emulations.
- Several bug fixes.

## v1.1.0 (2021-04-16)

- Compatible with **OMNeT++ 5.6.2** and **INET 4.2.2**.
- Tested on Ubuntu 16.04, 18.04, 20.04, macOS Catalina, and Windows 7.
