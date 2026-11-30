#pragma once
#include <string>

#include "Inventory.h"
#include "Order.h"
#include "linkedList.h"
#include "robot.h"
#include "warehouse.h"

using namespace std;

// One pickup action at a specific rack inside a trip
struct planned_stop {
  string rack_id;
  string location_id;
  string product_id;
  int quantity;
  int unit_weight;
  bool collected;  // used by Module 6 to prevent double deduction

  planned_stop()
      : quantity(0), unit_weight(0), collected(false) {}

  planned_stop(const string& rk, const string& loc, const string& pid, int qty, int wt)
      : rack_id(rk),
        location_id(loc),
        product_id(pid),
        quantity(qty),
        unit_weight(wt),
        collected(false) {}
};

// One movement leg between two locations with the weight carried on that leg
struct planned_leg {
  string from_location;
  string to_location;
  int distance;
  int carried_weight;
  double battery_cost;
  linkedList<string> route;

  planned_leg()
      : distance(0), carried_weight(0), battery_cost(0.0) {}
};

// One complete trip: start -> rack pickups -> packing station
struct planned_trip {
  int trip_number;
  string start_location;
  string destination_packing_location;
  linkedList<planned_stop*> stops;
  linkedList<planned_leg*> legs;
  int total_distance;
  int total_weight;
  double estimated_battery;
  bool completed;  // used by Module 6

  planned_trip()
      : trip_number(0),
        total_distance(0),
        total_weight(0),
        estimated_battery(0.0),
        completed(false) {}
};

// Full picking plan for one order and one selected robot
struct picking_plan {
  string order_id;
  string robot_id;
  bool valid;
  bool is_partial_shortage;
  linkedList<planned_trip*> trips;
  int total_distance;
  double total_estimated_battery;
  int total_weight;
  int total_trips;

  picking_plan()
      : valid(false),
        is_partial_shortage(false),
        total_distance(0),
        total_estimated_battery(0.0),
        total_weight(0),
        total_trips(0) {}
};

class picking_planner {
 public:
  // Frees all dynamically allocated stops, legs, trips, and the plan itself
  static void destroyPlan(picking_plan* plan);

  // Computes battery cost for a single leg using Module 2.3 formula
  static double computeLegBattery(int distance, double rate, int carried_weight, int max_capacity);

  // Finds nearest reachable PACKING location from `from_loc` (ties -> smaller location ID)
  static bool findNearestPackingStation(warehouse& w, const string& from_loc,
                                        string& out_packing_id, int& out_dist);

  // Checks if `ord` has enough available stock in `inv` (prints shortage details if not)
  static bool checkOrderStock(customer_order* ord, inventory& inv, bool allow_partial,
                              bool& out_is_partial, bool verbose = true);

  // Builds a picking plan for one specific robot and order (does NOT mutate inventory)
  static picking_plan* buildPlanForRobot(customer_order* ord, robot* r, warehouse& w,
                                         inventory& inv, bool allow_partial,
                                         string& out_fail_reason);

  // Evaluates all eligible Available robots and selects the best plan (Module 5 selection rule)
  static bool generatePlanForOrder(customer_order* ord, warehouse& w, inventory& inv,
                                   fleet_manager& fleet, bool allow_partial,
                                   picking_plan*& out_plan);

  // Scans pending_queue front-to-rear for oldest eligible order (skipped orders stay in queue)
  static customer_order* selectNextEligiblePendingOrder(order_manager& om, warehouse& w,
                                                        inventory& inv, fleet_manager& fleet,
                                                        picking_plan*& out_plan);

  // Displays the picking plan in console format
  static void displayPlan(const picking_plan* plan);

  // Reserves all items (all-or-nothing) and updates order + robot statuses upon confirmation
  static bool confirmAndAssignPlan(picking_plan* plan, order_manager& om, inventory& inv,
                                   fleet_manager& fleet, warehouse& w);
};
