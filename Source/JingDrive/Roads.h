#pragma once
#include <vector>

namespace jd {
struct Node { double x, y; };
struct Road { int a, b; double width; };
struct Block { double left, top, right, bottom; bool oldTown; };
const std::vector<Node>& nodes();
const std::vector<Road>& roads();
const std::vector<Block>& blocks();
const std::vector<Road>& promenades();
// Includes start and destination. Missing endpoints or disconnected graphs yield {}.
std::vector<int> route(int from, int to);
int nearest(double x, double y);
int meet(int i);
// Three race meetings and two free-drive destinations outside the race loop.
inline constexpr int destinationCount=5;
inline constexpr Node driftGate{158.,328.}, driftPad{158.,423.};
inline constexpr double driftHalfGate=10., driftHalfWidth=76., driftEnd=506.;
inline constexpr double artX[]={754.,836.,932.,1002.};
inline constexpr double artY[]={-1100.,-1008.,-905.,-826.,-740.};
int navigationNode(int i);
double height(double x, double y);
}
