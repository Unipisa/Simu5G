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

import simu5g.stack.mac.NrMacGnb;

//
// The MAC of a gNodeB that serves its cell through a transparent satellite. It
// is ~NrMacGnb, except for the timing of the uplink grants and for H-ARQ.
//
// The resource blocks of an uplink grant are those of the slot in which the
// transmission will be received, a fixed number of slots after the one in which
// the grant is sent. That number is the Koffset of TS 38.213, 4.2: it covers the
// longest round trip that a UE of the cell can have, so every slot is booked
// only once, and by the scheduling round of only one slot. The grant tells the
// UE when to transmit: earlier than the slot of reception by the propagation
// delay of that UE, which the UEs of a satellite cell compensate for since their
// first preamble (TS 38.211, 4.3.1).
//
// The slots are those of the carrier of the grant.
//
// A satellite cell has the H-ARQ processes of the parameters below instead of
// harqProcesses. Its UEs (~NtnNrMacUe) have the same, which they take from here.
// A process without feedback is free as soon as its PDU has been sent, and a PDU
// that is received with errors is lost. This avoids waiting for one round trip
// before the process can be used again (TR 38.821, 7.2.1.4). If there are
// processes of both kinds, the data of RLC AM, which recovers the losses, goes on
// those without feedback, and any other data on those with feedback, as long as
// there are free ones.
//
// The gNodeB does not grant new uplink data to a UE whose uplink processes are
// all taken by the previous grants.
//
// In a cell with no satellite (see ~NtnBinder) it works as ~NrMacGnb.
//
module NtnNrMacGnb extends NrMacGnb
{
    parameters:
        @class("NtnNrMacGnb");
        string ntnBinderModule = default("ntnBinder");
        // LteSchedulerEnbUl is not valid: it is in the list as the default of ~LteMacEnb, which is checked before being replaced
        ulSchedulerType @enum(NtnSchedulerGnbUl,NrSchedulerGnbUl,LteSchedulerEnbUl,-) = default("NtnSchedulerGnbUl");

        // Added to the time after which a missing H-ARQ feedback is taken as a NACK, and
        // to the time between a grant and its transmission. It has to cover the delay
        // of the wired link to the gateway, if that has any
        double ntnGrantProcessingDelay @unit(s) = default(0s);

        int ntnHarqProcesses = default(32);    // Per UE and carrier, in each direction. From 1 to 32

        // The processes without feedback: "all", or a list of numbers and ranges such as "0,4-7". They are
        // downlinkHARQ-FeedbackDisabled and the mode B of uplinkHARQ-Mode of TS 38.331. The uplink
        // has feedback by default, as the loss of a buffer status report costs more than one round trip
        string ntnDownlinkHarqFeedbackDisabled = default("all");
        string ntnUplinkHarqModeB = default("");

        @signal[ntnGrantActivationLead](type=simtime_t);
        @statistic[ntnGrantActivationLead](title="Time between an uplink grant and the transmission it is for"; unit="s"; source="ntnGrantActivationLead"; record=mean,min,max);
}
