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

package simu5g.ntn.visualizer;

import inet.mobility.static.StationaryMobility;
import inet.visualizer.canvas.mobility.MobilityCanvasVisualizer;
import inet.visualizer.canvas.scene.GeoHorizonCanvasVisualizer;
import inet.visualizer.canvas.scene.GeoSkyViewCanvasVisualizer;
import inet.visualizer.canvas.scene.NetworkNodeCanvasVisualizer;

//
// Marks a place on the map of ~WorldMapVisualizer.
//
module MapMarker
{
    parameters:
        @display("i=misc/town;is=vs");
        // Nothing here may depend on the configuration of the other mobility modules, nor draw random
        // numbers, as the default initial position does: that would change the results of the simulation
        mobility.initFromDisplayString = false;
        mobility.updateFromDisplayString = false;
        mobility.initialX = 0m;
        mobility.initialY = 0m;
        mobility.initialZ = 0m;
        mobility.constraintAreaMinX = -inf m;
        mobility.constraintAreaMinY = -inf m;
        mobility.constraintAreaMinZ = -inf m;
        mobility.constraintAreaMaxX = inf m;
        mobility.constraintAreaMaxY = inf m;
        mobility.constraintAreaMaxZ = inf m;
    submodules:
        mobility: StationaryMobility {
            @display("p=60,60;is=s");
        }
}

//
// Shows the satellites of a network on a world map, with their trails, their
// velocity and the area from which they are visible. A second view shows the sky
// above a place on the ground, by default Pisa. The map is on the canvas of this
// module: open it in Qtenv to see it.
//
// The module must be at the top level of the network, next to a
// ~GeographicReferenceSystem called geoRef. It does not change the results of the
// simulation. The nodes on the ground are not on the map: they are too close to
// each other for its scale.
//
module WorldMapVisualizer like IWorldMapVisualizer
{
    parameters:
        @display("i=misc/globe;is=vs;bgb=197,227");
        string satelliteNodes = default("satellite or leo*[*]"); // The nodes to show, as names of modules of the network
        string satelliteMobilities = default("**.satellite.mobility or **.leo*[*].mobility"); // Their mobility modules
        string startTimeUtc = default(""); // yyyy-mm-dd-hh-mm-ss; the time at the start of the simulation, for the clock on the map; no clock if empty

        *.visualizationSubjectModule = "^.^";
        *.coordinateSystemModule = "^.^.geoRef";

        map.mapImage = default("maps/world-er"); // From INET
        map.minLongitude = default(-170deg); // Where the image starts
        map.maxLongitude = default(190deg);
        map.epoch = startTimeUtc == "" ? "" : substring(startTimeUtc, 0, 10) + "T" + replace(substring(startTimeUtc, 11), "-", ":") + "Z";

        networkNodeVisualizer.nodeFilter = satelliteNodes;

        satelliteVisualizer.moduleFilter = satelliteMobilities;
        satelliteVisualizer.displayPositions = default(true);
        satelliteVisualizer.displayMovementTrails = default(true);
        satelliteVisualizer.movementTrailSegmentHideThreshold = default(100);
        satelliteVisualizer.displayOrientations = default(true);
        satelliteVisualizer.orientationProjection = default("isometric");
        satelliteVisualizer.displayVelocities = default(true);
        satelliteVisualizer.velocityProjection = default("isometric");
        satelliteVisualizer.velocityArrowScale = default(300);

        horizonVisualizer.mapVisualizer = "^.map";
        horizonVisualizer.moduleFilter = satelliteMobilities;
        horizonVisualizer.displayVisibility = default(true);

        skyViewVisualizer.observerFilter = "**." + fullName() + ".marker.mobility";
        skyViewVisualizer.targetFilter = satelliteMobilities;
        skyViewVisualizer.elevationMask = default(10deg);

        marker.mobility.coordinateSystemModule = "^.^.^.geoRef";
        marker.mobility.initialLatitude = default(43.7206507deg); // Largo Lucio Lazzarino, Pisa
        marker.mobility.initialLongitude = default(10.3894213deg);
        marker.mobility.initialAltitude = default(10m);
    submodules:
        map: LocalGeoMapCanvasVisualizer {
            @display("p=59,40;is=vs");
        }
        networkNodeVisualizer: NetworkNodeCanvasVisualizer {
            @display("p=59,85;is=vs");
        }
        satelliteVisualizer: MobilityCanvasVisualizer {
            @display("p=59,130;is=vs");
        }
        horizonVisualizer: GeoHorizonCanvasVisualizer {
            @display("p=59,175;is=vs");
        }
        skyViewVisualizer: GeoSkyViewCanvasVisualizer {
            @display("p=59,220;is=vs");
        }
        marker: MapMarker {
            @display("p=135,40");
        }
}
