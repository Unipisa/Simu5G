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

#ifndef _NTNPROPAGATION_H_
#define _NTNPROPAGATION_H_

#include <vector>

#include <omnetpp.h>

#include "simu5g/common/LteCommon.h"

namespace simu5g {

using namespace omnetpp;

struct FrequencySelectiveScenarioParameters;

/**
 * The propagation formulas of 3GPP TR 38.811 for one hop of a satellite path at a given frequency.
 *
 * It knows nothing of nodes, links and of the radio medium, and keeps no state: whoever uses it
 * keeps the state of a link and passes it. Losses are in dB, elevations in degrees, seen from the
 * ground end of the hop. The tables are read at the reference elevation nearest to the actual one,
 * between 10 and 90 degrees.
 */
class NtnPropagation
{
  public:
    /** The frequency-selective fading of a link: clusters with their delay, power and Doppler shift. */
    struct FadingState
    {
        // what the clusters were drawn for
        bool los = false;
        int angleIndex = -1;
        DeploymentScenario scenario = UNKNOWN_SCENARIO;

        simtime_t referenceTime;
        double losLinearPower = 0.0;
        double losDopplerHz = 0.0;
        double losInitialPhaseRad = 0.0;
        std::vector<double> delaysSeconds;
        std::vector<double> linearPowers;
        std::vector<double> dopplerHz;
        std::vector<double> initialPhaseRad;
    };

  private:
    double frequencyHz_ = 0;
    double frequencyGHz_ = 0;
    bool isSband_ = true;    // which of the two sets of tables applies

    const FrequencySelectiveScenarioParameters& getFadingParameters(DeploymentScenario scenario, bool los) const;

  public:
    NtnPropagation() {}
    explicit NtnPropagation(double frequencyHz);

    static bool isNtnScenario(DeploymentScenario scenario);

    /** The probability of line of sight (section 6.6.1). */
    static double computeLosProbability(DeploymentScenario scenario, double elevation);

    /**
     * The basic path loss without the shadowing (section 6.6.2): free space over the given distance,
     * in m, and clutter in NLOS.
     */
    double computePathLoss(DeploymentScenario scenario, double distance, double elevation, bool los) const;

    /** The standard deviation of the shadowing (section 6.6.2). */
    double getShadowingStdDev(DeploymentScenario scenario, double elevation, bool los) const;

    /**
     * The penetration loss of a building (section 6.6.3), for a ground end with the given standard
     * normal deviate: its place in the distribution of the loss.
     */
    double computeBuildingPenetrationLoss(double elevation, double deviate, bool thermallyEfficient) const;

    /** The absorption by atmospheric gases (section 6.6.4). */
    double computeAtmosphericLoss(double elevation) const;

    /** The ionospheric or the tropospheric scintillation (section 6.6.6). */
    double computeScintillationLoss(double elevation) const;

    /** Whether the state was drawn for these conditions, and can be kept. */
    bool isFadingStateValid(const FadingState& state, DeploymentScenario scenario, double elevation, bool los) const;

    /** How far the ground end moves before the clusters are drawn again, in m (the correlation distances of section 6.7.2). */
    static double getFadingCorrelationDistance(DeploymentScenario scenario, bool los);

    /** Draws the clusters of a link (section 6.7.2) from the random number generators of the given component. */
    FadingState drawFadingState(cComponent *rng, DeploymentScenario scenario, double elevation, bool los, double maxDopplerHz, simtime_t time) const;

    /** The gain of the fading at the given time and frequencies, in dB. */
    static std::vector<double> computeFadingGain(const FadingState& state, simtime_t time, const std::vector<double>& frequenciesHz);

    /**
     * The SINR over the two hops of a transparent satellite, from the SINR of each, in dB.
     *
     * The payload has a fixed output power: the relay always radiates its configured power, shared
     * between the amplified signal and the amplified noise of the first hop in the ratio s1 : 1. The
     * SINR of the second hop, s2, counts that whole power as signal, so the result is
     *     s = s1 * s2 / (s1 + s2 + 1)
     * and not the harmonic 1 / (1/s1 + 1/s2) (Maral-Bousquet, chap. 5), which is exact only for a
     * payload with a fixed gain. The two coincide at high SINR; at s1 = s2 = 0 dB the harmonic form
     * is 1.76 dB optimistic.
     */
    static double combineHopSinr(double firstHopSinr, double secondHopSinr);

    /**
     * The reference signal power received over the two hops, in dBm, from the SINR of the first and
     * the power received on the second: only the share s1 / (1 + s1) of what the relay radiates is
     * signal (see combineHopSinr()). The noise it radiates does not correlate with the reference
     * signal, so a UE does not measure it either.
     */
    static double combineHopRsrp(double firstHopSinr, double secondHopRsrp);
};

} // namespace simu5g

#endif
