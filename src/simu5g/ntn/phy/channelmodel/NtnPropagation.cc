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

#include "simu5g/ntn/phy/channelmodel/NtnPropagation.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>

#include "simu5g/ntn/phy/channelmodel/NtnChannelModelTables.h"

namespace simu5g {

using namespace omnetpp;

[[noreturn]] static void throwNotNtnScenario(DeploymentScenario scenario)
{
    const char *name = cEnum::get("simu5g::DeploymentScenario")->getStringFor(scenario);
    throw cRuntimeError("The scenario %s has no formula for a satellite link in TR 38.811: "
            "use NTN_OPEN, NTN_RURAL, NTN_SUBURBAN, NTN_URBAN or NTN_DENSE_URBAN", name != nullptr ? name : "of the cell");
}

// The index in the tables of the reference elevation (10, 20, ..., 90 degrees) nearest to the given one
static int getAngleIndex(double elevation)
{
    int roundedAngle = static_cast<int>(std::round(elevation / 10.0)) * 10;
    return std::max(10, std::min(90, roundedAngle)) / 10 - 1;
}

NtnPropagation::NtnPropagation(double frequencyHz) :
    frequencyHz_(frequencyHz),
    frequencyGHz_(frequencyHz / 1e9),
    isSband_(frequencyGHz_ < 13.0)
{
}

bool NtnPropagation::isNtnScenario(DeploymentScenario scenario)
{
    switch (scenario) {
        case NTN_OPEN:
        case NTN_RURAL:
        case NTN_SUBURBAN:
        case NTN_URBAN:
        case NTN_DENSE_URBAN:
            return true;
        default:
            return false;
    }
}

double NtnPropagation::computeLosProbability(DeploymentScenario scenario, double elevation)
{
    int angleIndex = getAngleIndex(elevation);
    switch (scenario) {
        case NTN_OPEN:
            return 1.0;
        case NTN_DENSE_URBAN:
            return kDenseUrbanLosProb[angleIndex];
        case NTN_URBAN:
            return kUrbanLosProb[angleIndex];
        case NTN_SUBURBAN:
        case NTN_RURAL:
            return kSuburbanRuralLosProb[angleIndex];
        default:
            throwNotNtnScenario(scenario);
    }
}

double NtnPropagation::computePathLoss(DeploymentScenario scenario, double distance, double elevation, bool los) const
{
    if (!isNtnScenario(scenario))
        throwNotNtnScenario(scenario);
    if (distance <= 0.0)
        throw cRuntimeError("NtnPropagation::computePathLoss(): invalid distance %g m", distance);

    // free-space path loss (6.6-2)
    double pathLoss = 32.45 + 20 * std::log10(frequencyGHz_) + 20 * std::log10(distance);

    // The clutter loss is negligible in LOS.
    // TODO revisit whether it should apply to a feeder link, whose ground end is a gateway and not a terminal
    if (scenario == NTN_OPEN || los)
        return pathLoss;
    int angleIndex = getAngleIndex(elevation);
    if (scenario == NTN_SUBURBAN || scenario == NTN_RURAL)
        return pathLoss + (isSband_ ? kSuburbanRuralSbandClutterLoss[angleIndex] : kSuburbanRuralKabandClutterLoss[angleIndex]);
    return pathLoss + (isSband_ ? kUrbanSbandClutterLoss[angleIndex] : kUrbanKabandClutterLoss[angleIndex]);
}

double NtnPropagation::getShadowingStdDev(DeploymentScenario scenario, double elevation, bool los) const
{
    int angleIndex = getAngleIndex(elevation);
    switch (scenario) {
        case NTN_OPEN:
            return 0.0;
        case NTN_DENSE_URBAN:
            if (isSband_)
                return los ? kDenseUrbanSbandLosSf[angleIndex] : kDenseUrbanSbandNlosSf[angleIndex];
            return los ? kDenseUrbanKabandLosSf[angleIndex] : kDenseUrbanKabandNlosSf[angleIndex];
        case NTN_URBAN:
            return los ? kUrbanLosSf[angleIndex] : kUrbanNlosSf[angleIndex];
        case NTN_SUBURBAN:
        case NTN_RURAL:
            if (isSband_)
                return los ? kSuburbanRuralSbandLosSf[angleIndex] : kSuburbanRuralSbandNlosSf[angleIndex];
            return los ? kSuburbanRuralKabandLosSf[angleIndex] : kSuburbanRuralKabandNlosSf[angleIndex];
        default:
            throwNotNtnScenario(scenario);
    }
}

double NtnPropagation::computeBuildingPenetrationLoss(double elevation, double deviate, bool thermallyEfficient) const
{
    const BuildingPenetrationCoefficients& coeffs = thermallyEfficient ? kThermallyEfficientBuildingCoefficients : kTraditionalBuildingCoefficients;
    double logFrequency = std::log10(frequencyGHz_);

    double horizontalMedianLoss = coeffs.r + coeffs.s * logFrequency + coeffs.t * std::pow(logFrequency, 2);
    double elevationCorrection = 0.212 * elevation;
    double mu1 = horizontalMedianLoss + elevationCorrection;
    double mu2 = coeffs.w + coeffs.x * logFrequency;
    double sigma1 = coeffs.u + coeffs.v * logFrequency;
    double sigma2 = coeffs.y + coeffs.z * logFrequency;

    double a = deviate * sigma1 + mu1;
    double b = deviate * sigma2 + mu2;
    constexpr double c = -3.0;
    return 10.0 * std::log10(std::pow(10.0, 0.1 * a) + std::pow(10.0, 0.1 * b) + std::pow(10.0, 0.1 * c));
}

double NtnPropagation::computeAtmosphericLoss(double elevation) const
{
    // The baseline ignores the absorption below 10 GHz, except for elevations below 10 degrees when
    // the frequency is above 1 GHz. Otherwise it is A_zenith(f) / sin(elevation), with A_zenith
    // from ITU-R P.676 Figure 6.
    if (!((elevation < 10.0 && frequencyGHz_ > 1.0) || frequencyGHz_ >= 10.0))
        return 0.0;

    int roundedFrequencyGHz = static_cast<int>(std::round(frequencyGHz_));
    roundedFrequencyGHz = std::max(0, std::min(static_cast<int>(kAtmosphericAbsorption.size()) - 1, roundedFrequencyGHz));
    double sinElevation = std::max(std::sin(elevation * M_PI / 180.0), std::numeric_limits<double>::epsilon());
    return kAtmosphericAbsorption[roundedFrequencyGHz] / sinElevation;
}

double NtnPropagation::computeScintillationLoss(double elevation) const
{
    // the approximation of the ionospheric scintillation (6.6.6.1.4) below 6 GHz, the table of the
    // tropospheric one (6.6.6.2.1) above
    if (frequencyGHz_ < 6.0)
        return 6.22 / std::pow(frequencyGHz_, 1.5);
    return kTroposphericScintillationLoss[getAngleIndex(elevation)];
}

const FrequencySelectiveScenarioParameters& NtnPropagation::getFadingParameters(DeploymentScenario scenario, bool los) const
{
    switch (scenario) {
        case NTN_DENSE_URBAN:
            if (los)
                return isSband_ ? kDenseUrbanLosSband : kDenseUrbanLosKaband;
            return isSband_ ? kDenseUrbanNlosSband : kDenseUrbanNlosKaband;
        case NTN_URBAN:
            if (los)
                return isSband_ ? kUrbanLosSband : kUrbanLosKaband;
            return isSband_ ? kUrbanNlosSband : kUrbanNlosKaband;
        case NTN_SUBURBAN:
            if (los)
                return isSband_ ? kSuburbanLosSband : kSuburbanLosKaband;
            return isSband_ ? kSuburbanNlosSband : kSuburbanNlosKaband;
        case NTN_RURAL:
            if (los)
                return isSband_ ? kRuralLosSband : kRuralLosKaband;
            return isSband_ ? kRuralNlosSband : kRuralNlosKaband;
        default:
            throwNotNtnScenario(scenario);
    }
}

double NtnPropagation::getFadingCorrelationDistance(DeploymentScenario scenario, bool los)
{
    switch (scenario) {
        case NTN_DENSE_URBAN:
        case NTN_URBAN:
        case NTN_SUBURBAN:
            return los ? 30.0 : 40.0;
        case NTN_RURAL:
            return los ? 50.0 : 36.0;
        default:
            throwNotNtnScenario(scenario);
    }
}

bool NtnPropagation::isFadingStateValid(const FadingState& state, DeploymentScenario scenario, double elevation, bool los) const
{
    return state.scenario == scenario && state.los == los && state.angleIndex == getAngleIndex(elevation);
}

NtnPropagation::FadingState NtnPropagation::drawFadingState(cComponent *rng, DeploymentScenario scenario, double elevation, bool los,
        double maxDopplerHz, simtime_t time) const
{
    constexpr double epsilon = 1e-12;
    const FrequencySelectiveScenarioParameters& params = getFadingParameters(scenario, los);
    int angleIndex = getAngleIndex(elevation);

    FadingState state;
    state.los = los;
    state.angleIndex = angleIndex;
    state.scenario = scenario;
    state.referenceTime = time;

    double delaySpread = std::pow(10.0, rng->normal(params.muLgDs[angleIndex], params.sigmaLgDs[angleIndex]));
    delaySpread = std::max(delaySpread, epsilon);

    int numClusters = std::max(params.numClusters[angleIndex], 1);
    std::vector<double>& delays = state.delaysSeconds;
    delays.resize(numClusters);
    for (double& delay : delays) {
        double sample = std::max(rng->uniform(0.0, 1.0), epsilon);
        delay = -params.rTau[angleIndex] * delaySpread * std::log(sample);
    }
    std::sort(delays.begin(), delays.end());
    double minDelay = delays.front();
    for (double& delay : delays)
        delay -= minDelay;

    std::vector<double>& powers = state.linearPowers;
    powers.resize(numClusters);
    double powerSum = 0.0;
    for (int i = 0; i < numClusters; ++i) {
        double shadowingDb = rng->normal(0.0, 3.0);
        double decay = std::exp(-delays[i] * (params.rTau[angleIndex] - 1.0) / (params.rTau[angleIndex] * delaySpread));
        powers[i] = decay * std::pow(10.0, -shadowingDb / 10.0);
        powerSum += powers[i];
    }
    powerSum = std::max(powerSum, epsilon);
    for (double& power : powers)
        power /= powerSum;

    if (params.hasLosComponent) {
        double kDb = rng->normal(params.muK[angleIndex], params.sigmaK[angleIndex]);
        double kLinear = std::pow(10.0, kDb / 10.0);
        state.losLinearPower = kLinear / (kLinear + 1.0);
        for (double& power : powers)
            power /= (kLinear + 1.0);
    }

    state.dopplerHz.resize(numClusters);
    state.initialPhaseRad.resize(numClusters);
    for (int i = 0; i < numClusters; ++i) {
        double angle = rng->uniform(0.0, 2.0 * M_PI);
        state.dopplerHz[i] = maxDopplerHz * std::cos(angle);
        state.initialPhaseRad[i] = rng->uniform(0.0, 2.0 * M_PI);
    }

    double losAngle = rng->uniform(0.0, 2.0 * M_PI);
    state.losDopplerHz = maxDopplerHz * std::cos(losAngle);
    state.losInitialPhaseRad = rng->uniform(0.0, 2.0 * M_PI);
    return state;
}

std::vector<double> NtnPropagation::computeFadingGain(const FadingState& state, simtime_t time, const std::vector<double>& frequenciesHz)
{
    double elapsedTime = (time - state.referenceTime).dbl();
    std::vector<double> gain(frequenciesHz.size());
    for (size_t band = 0; band < frequenciesHz.size(); ++band) {
        std::complex<double> response(0.0, 0.0);
        for (size_t cluster = 0; cluster < state.linearPowers.size(); ++cluster) {
            double phase = state.initialPhaseRad[cluster]
                + 2.0 * M_PI * state.dopplerHz[cluster] * elapsedTime
                - 2.0 * M_PI * frequenciesHz[band] * state.delaysSeconds[cluster];
            response += std::polar(std::sqrt(state.linearPowers[cluster]), phase);
        }
        if (state.losLinearPower > 0.0) {
            double losPhase = state.losInitialPhaseRad + 2.0 * M_PI * state.losDopplerHz * elapsedTime;
            response += std::polar(std::sqrt(state.losLinearPower), losPhase);
        }
        gain[band] = linearToDb(std::max(std::norm(response), std::numeric_limits<double>::epsilon()));
    }
    return gain;
}

double NtnPropagation::combineHopSinr(double firstHopSinr, double secondHopSinr)
{
    double first = dBToLinear(firstHopSinr);
    double second = dBToLinear(secondHopSinr);
    return linearToDb(first * second / (first + second + 1.0));
}

double NtnPropagation::combineHopRsrp(double firstHopSinr, double secondHopRsrp)
{
    return secondHopRsrp - linearToDb(1.0 + 1.0 / dBToLinear(firstHopSinr));
}

} // namespace simu5g
