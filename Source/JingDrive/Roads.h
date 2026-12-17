#pragma once
#include <vector>

namespace jd {
struct Node { double x, y; };
enum class BridgeRun { East, NorthAccess, NorthRing, SouthAccess, SouthRing };
struct Road {
    int a, b;
    double width;
    bool curved=false;
    Node control{};
    bool elevated=false;
    BridgeRun run=BridgeRun::East;
};
struct Block { double left, top, right, bottom; bool oldTown; };
struct MountainJunction { Node centre; double radius; };
const std::vector<Node>& nodes();
const std::vector<Road>& roads();
const std::vector<Block>& blocks();
const std::vector<Road>& promenades();
// Centreline and its planar derivative, parameterized from node a to b.
Node roadPoint(const Road& edge,double t);
Node roadTangent(const Road& edge,double t);
const std::vector<MountainJunction>& mountainJunctions();
// Includes start and destination. Missing endpoints or disconnected graphs yield {}.
std::vector<int> route(int from, int to);
int nearest(double x, double y);
int nearest(double x, double y, bool westDeck);
bool westNode(int nodeId);
void updateDeck(bool& westDeck,Node from,Node to);
int meet(int i);
// Preserve the saved/navigation indices for the existing city destinations.
inline constexpr int bridgeMeet=3, northLoopMeet=4, southLoopMeet=5, meetingCount=6;
inline constexpr int bridgeDestination=5, northLoopDestination=6, southLoopDestination=7, destinationCount=8;
inline constexpr Node driftGate{158.,328.}, driftPad{158.,423.};
inline constexpr double driftHalfGate=10., driftHalfWidth=76., driftEnd=506.;
inline constexpr double artX[]={754.,836.,932.,1002.};
inline constexpr double artY[]={-1100.,-1008.,-905.,-826.,-740.};
inline constexpr Node bridgeEntrance{1002.,-740.}, bridgeExit{1002.,-905.};
inline constexpr Node bridgeStart{1057.,-740.}, bridgeFinish{1057.,-905.};
inline constexpr double bridgeHalfWidth=6.5, bridgeWallX=1030., bridgeWallHalfGap=9.;
inline constexpr Node northLoopStart{-811.,-354.}, southLoopStart{-811.,-26.};
inline constexpr Node northLoopTurn{-440.,-740.}, southLoopTurn{-440.,308.};
inline constexpr Node northLoopJoin{-676.,-494.}, southLoopJoin{-676.,111.};
int navigationNode(int i);
const std::vector<int>& bridgeCourse();
// One lap, with the start gate repeated at the end.
const std::vector<int>& loopCourse(int meetId);
double bridgeDeckHeight(double x);
double bridgeClearance(Node p);
double bridgeDrivingLimit(double x);
double height(double x, double y, bool westDeck=false);
Node groundGradient(Node p, bool westDeck=false);
}
