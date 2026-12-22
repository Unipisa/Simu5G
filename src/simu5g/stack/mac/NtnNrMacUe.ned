//
//                  Simu5G
//
// Authors: Giovanni Nardini, Giovanni Stea, Antonio Virdis (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

package simu5g.stack.mac;

//
// NR MAC for a User Equipment served through a transparent NTN path. It is
// ~NrMacUe with the random-access and buffer-status-report counters
// re-dimensioned for satellite round-trip delay. It also sends no preamble while
// it is not needed: during an ongoing random access, i.e. until contention is
// resolved (TS 38.321 clauses 5.1.4 and 5.1.5), and while a grant is held that is
// not yet valid (clause 5.4.5, NOTE 2). Terrestrially both last a few slots; here
// they last a round trip, and the inherited MAC sent a new preamble in the
// meantime.
//
// Buffer status reports follow TS 38.321 clause 5.4.5. The inherited MAC reports only
// after a successful random access. Here:
//
//   - a Regular BSR is triggered when data arrives at an empty UE and when
//     retxBSR-Timer expires with data still waiting; it is the only one that may
//     start a random access;
//   - a Periodic BSR is triggered by periodicBSR-Timer and only uses a grant that
//     comes anyway;
//   - a Padding BSR is added to a PDU that leaves enough of its grant unused. It
//     reports zero when the data is over, so the gNodeB stops granting on an old
//     report, and the remaining data when the space was too small for another PDU;
//   - sending a report restarts both timers, and receiving a grant restarts
//     retxBSR-Timer.
//
// Not modelled: logical channel priorities and per-LCG reports, which this MAC does
// not have. A grant that finds no data at all is skipped, with no PDU just for a
// report, as with TS 38.321 skipUplinkTxDynamic (clause 5.4.3.1.3).
//
// The inherited defaults are all far shorter than one round trip -- a 20-slot
// RA response window and a 320-slot BSR retransmission timer against 541ms for
// GEO -- so the UE re-fires a preamble roughly every 20ms while the response
// needs 541ms to arrive, and re-triggers BSRs long before any grant can return.
//
// TWO CAVEATS ABOUT WHAT THESE PARAMETERS MEAN HERE.
//
// First, Simu5G models no Scheduling Request at all: there is no PUCCH, no SR
// resource and no sr-ProhibitTimer, and a backlogged UE with no grant fires a
// RACH preamble instead. The RA response window therefore carries three 3GPP
// roles at once -- the RAR window start offset, the RAR window itself, and
// sr-ProhibitTimer -- so its total exceeds any legal TS 38.331
// ra-ResponseWindow value (that enumeration caps at sl80). That is a property
// of this model, not a spec-legal configuration, and it is why the offset and
// the window are declared separately below.
//
// Second, splitting them changes no behaviour: Simu5G has no RAR monitoring,
// and macHandleRac() accepts a response whenever it arrives with no window
// check. The split exists for traceability and for the migration described at
// the end of this comment.
//
// Values are derived from 3GPP, not chosen by hand:
//
//   RTD (TR 38.821 clause 7.2.2.2, transparent architecture)
//       GEO 541.46ms, LEO 25.77ms
//
//   ntnRaResponseWindowOffset (TR 38.821 clause 7.2.1.1.1.2)
//       "Introduce an offset for the start of the ra-ResponseWindow for NTN."
//       The offset equals the round-trip delay: GEO 542ms, LEO 26ms.
//
//   ntnRaResponseWindow (same clause)
//       "the RAR monitoring duration shall cover at least 2 * maximum
//       differential delay", which the report gives as 20.6ms for GEO and
//       6.36ms for LEO. Rounded up to the next legal TS 38.331
//       ra-ResponseWindow value: sl40 and sl8. Note this scales with the
//       spread across the cell, i.e. with beam size, NOT with the round-trip
//       delay.
//
//   ntnRetxBsrTimer
//       Smallest TS 38.331 retxBSR-Timer value above the RTD, but never below
//       the inherited default: GEO sf640; LEO keeps sf320, which already
//       clears the 25.77ms LEO round trip twelvefold.
//
//   ntnRacBackoffMax
//       Largest TS 38.321 backoff-indicator value not exceeding twice the RTD:
//       GEO 960ms, LEO 40ms. Rel-17 scales the backoff for NTN through
//       scalingFactorBI; this is the equivalent by configuration. Inert in a
//       single-UE scenario, since a collision needs two UEs sharing a preamble
//       in one gNodeB slot.
//
//   maxRacAttempts is left at its inherited 10, the legal preambleTransMax
//   value n10. An attempt fails on a collision, when no response arrives, and
//   when contention resolution times out; the count restarts only when a random
//   access completes. After the last one a random access problem is indicated to
//   RRC, which declares radio link failure (TS 38.321 clause 5.1.4, TS 38.331
//   clause 5.3.10.3) and releases the link at both ends. The UE then stays
//   disconnected, unless rrc.bearerManagement.t311 is set for it to re-establish.
//   The inherited MAC restarts the count and retries for ever instead.
//
// The values are expressed in TIME and converted to slot counts against the
// actual slot duration in NtnNrMacUe::refreshNtnCounters(). The inherited
// parameters are slot counts, so a NED-only version would have to assume a slot
// duration; at numerology 0 slots and milliseconds coincide, which is exactly
// why such a version would look right in the smoke scenarios and silently halve
// every timeout at numerology 1.
//
// The conversion runs at the start of every slot rather than during
// initialisation, for two reasons that happen to agree. The round-trip delay it
// derives from comes from geometry, and no radio holds a valid position until
// inet::INITSTAGE_SINGLE_MOBILITY -- after every Simu5G init stage. And a real UE
// latches these durations when the procedure starts, not once at configuration:
// the RAR window length is fixed when the preamble is sent.
//
// ntnRaResponseWindowOffset is the value here that will become per-UE once a
// scenario has more than one cell, because it tracks that UE's own round trip
// rather than the cell's worst case; ntnRaResponseWindow tracks differential
// delay across the beam and stays a cell-level constant, as does ntnRetxBsrTimer.
// What blocks mixed LEO/GEO scenarios is the absence of handover and dynamic
// association, not these counters.
//
module NtnNrMacUe extends NrMacUe
{
    parameters:
        @class("NtnNrMacUe");

        // Both directions allocate through firstAvailable(), so HARQ is N-process
        // stop-and-wait and throughput is capped at N * TBS / RTT. Keeping the pipe full
        // needs one process per slot of round trip: about 26 for LEO-600 and 42 for
        // LEO-1200, but 541 for GEO. 32 is the Rel-17 ceiling
        // (nrofHARQ-ProcessesForPDSCH-v1700), so it covers LEO and cannot cover GEO --
        // which is why 3GPP also specifies feedback disabling, see harqFeedbackEnabledDl
        // below.
        //
        // This must match the value on the peer: LteHarqBufferRx is sized from the
        // receiver's own harqProcesses while the transmitter picks an ACID from its own,
        // so a mismatch indexes out of range. ~NtnNrNic sets the same value for the gNodeB.
        //
        // 32 exceeds the 4-bit HARQ process ID field of a real DCI; TR 38.821 clause 6.4.2
        // lists several ways round that (slot-number based IDs, virtual IDs, reuse within
        // the round-trip delay) without converging on one. Simu5G does not model DCI, so
        // the choice is free here -- but it is a real constraint in a deployment.
        harqProcesses = default(32);

        // Downlink feedback off, uplink feedback on (TR 38.821 clause 7.2.1.4 treats the two as
        // separate decisions). This suits GEO with RLC UM, over which each opposite choice was
        // measured to cost: feedback in downlink about 40% of downlink throughput, since the
        // pool becomes stop-and-wait; none in uplink about 30% of uplink throughput, since
        // uplink losses are heavier and take the buffer status report with them.
        //
        // Other cases want something else. Over LEO, 32 processes cover the round trip, so
        // feedback is worth having in both directions. With RLC AM over GEO, whose losses RLC
        // recovers, uplink feedback only holds processes back: use the lists below to leave it
        // to process 0, for Msg3. A PDU takes a process with feedback unless it carries RLC AM
        // data only, and one of the other kind if none is free.
        //
        // In a real network the gNodeB picks the process of every grant. Here the UE picks it
        // when it transmits, because grants carry no process ID.
        harqFeedbackEnabledDl = default(false);
        harqFeedbackEnabledUl = default(true);

        // Processes without feedback, e.g. "1-31" or "0,4-7"; the others have it. They have an
        // effect only when harqFeedbackEnabledDl/Ul, which covers all processes at once, is true.
        // TS 38.331 calls them downlinkHARQ-FeedbackDisabled and uplinkHARQ-Mode (mode B). Must
        // match at the gNodeB and at the UE.
        string ntnDownlinkHarqFeedbackDisabled = default("");
        string ntnUplinkHarqModeB = default("");

        // A negative value means "derive from this cell's round-trip delay"; an explicit
        // assignment is positive and wins untouched. The derivations are in NtnNrMacUe.cc,
        // because they need geometry that does not exist until after every Simu5G init stage.
        //
        //   ntnRaResponseWindowOffset  = RTD (TR 38.821 clause 7.2.1.1.1.2 introduces an offset
        //                                for the *start* of the RAR window, rather than a longer
        //                                window)
        //   ntnRetxBsrTimer            = smallest legal retxBSR-Timer above the RTD
        //   ntnRacBackoffMax           = largest TS 38.321 backoff indicator below twice the RTD
        double ntnRaResponseWindowOffset @unit(s) = default(-1s);
        double ntnRetxBsrTimer @unit(s) = default(-1s);
        double ntnRacBackoffMax @unit(s) = default(-1s);

        // TS 38.331 periodicBSR-Timer; zero = infinity. The default is the one of TS 38.331,
        // sf10, and is not scaled with the round trip: grants come in bursts one round trip
        // apart, and a timer longer than that expires after the burst that could have carried
        // the report, leaving the UE to wait for retxBSR-Timer and a new random access.
        double ntnPeriodicBsrTimer @unit(s) = default(10ms);

        // Not geometry-derived. This one covers twice the maximum *differential* delay across the
        // cell -- a beam-footprint property, not a path length -- so it needs the beam and
        // coverage model that this branch does not have yet. TR 38.821 clause 7.2.1.1.1.2 gives
        // 10.3ms for GEO and 3.18ms for LEO, doubled and rounded to a legal ra-ResponseWindow;
        // 40ms is the conservative choice for both, and an over-long window costs nothing on the
        // success path because macHandleRac() clears the timer as soon as the response arrives.
        double ntnRaResponseWindow @unit(s) = default(40ms);

        double ntnRacBackoffMin @unit(s) = default(0s);

        // TS 38.331 ra-ContentionResolutionTimer (sf8..sf64). It starts one round trip after
        // Msg3 (TS 38.321 clause 5.1.5), so it covers scheduling delay at the gNodeB only.
        double ntnRaContentionResolutionTimer @unit(s) = default(64ms);

        string bearerManagementModule = default("^.rrc.bearerManagement"); // notified of random access problems

        // Distinguishes a HARQ stall from a RAC storm or RLC timeout, which otherwise
        // look identical from delivery counters alone. ntnHarqTxOccupancy is the level
        // (scales with the round trip while a process awaits feedback; the gNodeB's
        // receive-side occupancy, ~NtnNrMacGnb, does not); ntnHarqTxStall is the loss it
        // causes, sampled only on granted slots so its mean is the fraction lost to a
        // full pool. Scalars only -- both are sampled every slot.
        @signal[ntnHarqTxOccupancy];
        @statistic[ntnHarqTxOccupancy](title="Occupied transmit HARQ processes at the UE"; unit=""; source="ntnHarqTxOccupancy"; record=mean,max);
        @signal[ntnHarqTxStall];
        @statistic[ntnHarqTxStall](title="Granted slots lost to a full transmit HARQ pool"; unit=""; source="ntnHarqTxStall"; record=mean,sum);

        @signal[ntnRacPreambles];
        @statistic[ntnRacPreambles](title="Random-access preambles sent"; unit=""; source="ntnRacPreambles"; record=count);

        @signal[ntnRacProblem];
        @statistic[ntnRacProblem](title="Random access problems indicated to RRC"; unit=""; source="ntnRacProblem"; record=count);

        @signal[ntnBsrSent];
        @statistic[ntnBsrSent](title="Buffer status reports sent"; unit=""; source="ntnBsrSent"; record=count);

        @signal[ntnPaddingBsrSent];
        @statistic[ntnPaddingBsrSent](title="Buffer status reports sent in padding"; unit=""; source="ntnPaddingBsrSent"; record=count);

        // promoteDueGrants() (.cc) aborts if more than one held grant comes due per tick
        // (a missed tick, not something to arbitrate between) or if more accumulate than
        // a round trip can legitimately hold (derived from the cell round-trip delay,
        // not configured, since the legitimate maximum scales with orbit and numerology).

        @signal[ntnGrantHoldTime];
        @statistic[ntnGrantHoldTime](title="Time a grant is held before it becomes valid"; unit="s"; source="ntnGrantHoldTime"; record=mean,max);
        @signal[ntnPendingGrants];
        @statistic[ntnPendingGrants](title="Grants held and not yet valid"; unit=""; source="ntnPendingGrants"; record=mean,max);
}
