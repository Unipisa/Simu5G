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

package simu5g.ntn.stack.mac;

import simu5g.stack.mac.NrMacUe;

//
// The NR MAC of a UE that can be served through a transparent satellite. It is
// ~NrMacUe, except that in a satellite cell:
//
//  - an uplink grant is for the time that the gNodeB tells (see ~NtnNrMacGnb),
//    and the UE holds it until then;
//  - the H-ARQ processes are those of the gNodeB (see ~NtnNrMacGnb), not those of
//    harqProcesses;
//  - the UE sends no preamble while it holds grants or waits for the resolution of
//    the contention. After maxRacAttempts preambles with no success there is a radio
//    link failure (TS 38.321, 5.1.4);
//  - the UE does a random access only for a Regular BSR: when data arrives and there
//    was none of the same or of a higher priority, or if retxBSR-Timer expires while
//    there is data to send. It also sends a BSR in the first PDU after the expiry of
//    periodicBSR-Timer, and in any PDU with enough space left (TS 38.321, 5.4.5);
//  - the timers of the random access and of the buffer status reports are those of
//    the parameters below, which replace raResponseWindow, retxBsrTimer,
//    racBackoffMin and racBackoffMax. The latter still apply in a terrestrial cell.
//
// A negative value of a parameter means that the timer is derived from the
// longest round trip that a UE of the cell can have, by default 541.5 ms with a
// GEO satellite. The times are converted to slots of the UE.
//
module NtnNrMacUe extends NrMacUe
{
    parameters:
        @class("NtnNrMacUe");
        string ntnBinderModule = default("ntnBinder");
        string bearerManagementModule = default("^.rrc.bearerManagement");

        // A preamble has no response within the sum of these two. The first is the delay of the start
        // of the response window: by default, the round trip (TR 38.821, 7.2.1.1.1.2)
        double ntnRaResponseWindowOffset @unit(s) = default(-1s);
        double ntnRaResponseWindow @unit(s) = default(40ms);

        // How long the UE waits for a grant after Msg3, in addition to the round trip (TS 38.321, 5.1.5)
        double ntnRaContentionResolutionTimer @unit(s) = default(64ms);

        double ntnRetxBsrTimer @unit(s) = default(-1s);    // By default the shortest that covers the round trip

        // Not longer than the round trip: the data that arrives while the grants are on their way is not known to the gNodeB
        double ntnPeriodicBsrTimer @unit(s) = default(10ms);

        // The backoff after a failed random access. The maximum is by default the longest within two round trips
        double ntnRacBackoffMin @unit(s) = default(0s);
        double ntnRacBackoffMax @unit(s) = default(-1s);

        @signal[ntnGrantHoldTime](type=simtime_t);
        @statistic[ntnGrantHoldTime](title="Time that uplink grants are held for"; unit="s"; source="ntnGrantHoldTime"; record=mean,min,max);
        @signal[ntnHeldGrants](type=unsigned long);
        @statistic[ntnHeldGrants](title="Uplink grants held"; source="ntnHeldGrants"; record=mean,max);
        @signal[ntnGrantDropped](type=unsigned long);
        @statistic[ntnGrantDropped](title="Uplink grants for the same slot as another"; source="ntnGrantDropped"; record=count);
        @signal[ntnRacPreamble](type=unsigned long);
        @statistic[ntnRacPreamble](title="Preambles sent"; source="ntnRacPreamble"; record=count);
        @signal[ntnRacProblem](type=unsigned long);
        @statistic[ntnRacProblem](title="Radio link failures due to random access"; source="ntnRacProblem"; record=count);
        @signal[ntnBsrSent](type=unsigned long);
        @statistic[ntnBsrSent](title="Buffer status reports sent"; source="ntnBsrSent"; record=count);
        @signal[ntnPaddingBsrSent](type=unsigned long);
        @statistic[ntnPaddingBsrSent](title="Buffer status reports sent in the space left by the data"; source="ntnPaddingBsrSent"; record=count);
        @signal[ntnHarqTxOccupancy](type=unsigned long);
        @statistic[ntnHarqTxOccupancy](title="Uplink H-ARQ processes in use"; source="ntnHarqTxOccupancy"; record=mean,max);
        @signal[ntnHarqTxStall](type=unsigned long);
        @statistic[ntnHarqTxStall](title="Uplink grants that could not be used, as all H-ARQ processes were in use"; source="ntnHarqTxStall"; record=count);
}
