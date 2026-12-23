//
//                  Simu5G
//
// Copyright (C) 2012-2021 Giovanni Nardini, Giovanni Stea, Antonio Virdis et al. (University of Pisa)
// Copyright (C) 2022-2026 Giovanni Nardini, Giovanni Stea et al. (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

package simu5g.ntn.stack.rrc;

import simu5g.stack.rrc.ConnectionControlUe;

//
// The ~ConnectionControlUe of a UE that can be served through a satellite. It
// differs in how the UE chooses the cell to hand over to, and in how long the
// handover takes.
//
// Terrestrial beacons arrive together, and ~ConnectionControlUe hands over
// right after the first good one. Those of the satellites arrive at different
// times, as their paths have different lengths. So when the UE receives a cell
// better than its own by the hysteresis, it goes on collecting beacons for the
// beaconCollectionTime, and then hands over to the best cell among them, if it
// is still better than the serving one by the hysteresis. Without satellite cells involved, the UE behaves
// as with ~ConnectionControlUe.
//
// A satellite cell is lost if its beacon falls below minRssi, or if the UE
// receives none for servingCellTimeout: when the satellite sets, the beacons just
// stop. The UE then hands over to the best of the cells received within
// servingCellTimeout, without hysteresis, and it detaches if there is none. A
// detached UE attaches to the best cell as soon as it receives one. In 3GPP this is a
// radio link failure followed by the selection of a cell (TS 38.331, 5.3.10 and
// 5.3.7), which is not limited to the cells with an X2 link to the lost one.
//
// Compared with 3GPP TS 38.331, 5.5.4 and 5.5.5:
// - each cell is compared with the serving one only, as in event A3;
// - beaconCollectionTime is similar to timeToTrigger, but with a beacon per
//   second it does not check that the condition lasts;
// - a real UE reports all the cells that meet the condition, and the gNodeB
//   chooses. Here the UE chooses, and the gNodeB accepts the only cell reported.
//
// The handover is a single delay, as for terrestrial cells, with no messages on the
// radio. To enter a satellite cell it takes one round trip of that cell more than
// handoverLatency, for the random access. handoverLatency stands for the processing of
// the command and the synchronization to the cell (TS 38.331, 12 and TS 38.133,
// 6.1C). The delays of the measurement report, of the handover command and of
// RRCReconfigurationComplete are not modeled. After the handover, the MAC
// performs its own random access when the UE has uplink data.
//
simple NtnConnectionControlUe extends ConnectionControlUe
{
    parameters:
        @class(NtnConnectionControlUe);
        string ntnBinderModule = default("ntnBinder");

        // How long the UE collects beacons before it chooses. It must cover the differences between the
        // delays of the cells, or the late ones do not count: the default does for satellites at the same
        // altitude, above 10 degrees of elevation. With both GEO and LEO satellites it takes about 300ms
        double beaconCollectionTime @unit(s) = default(40ms);

        // How long the UE stays in a satellite cell without receiving its beacons. With a beacon
        // per second, the default lets two of them go missing
        double servingCellTimeout @unit(s) = default(2.5s);
}
