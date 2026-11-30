#pragma once
#include <string>

#include "Inventory.h"
#include "Order.h"
#include "PickingPlan.h"
#include "linkedList.h"
#include "robot.h"
#include "warehouse.h"

using namespace std;

class execution_manager {
 public:
  // Holds active assigned plans (supports "Assign but not execute now")
  linkedList<picking_plan*> active_plans;

  // Stores an already-confirmed picking plan for execution
  void addPlan(picking_plan* plan);

  // Searches for an active plan by order ID
  picking_plan* searchPlanByOrder(const string& order_id) const;

  // Removes and frees a plan from active_plans
  bool removePlan(const string& order_id);

  // Displays all currently assigned plans awaiting completion
  void displayActivePlans() const;

  // Returns the next uncompleted trip in a plan (or nullptr if all done)
  planned_trip* getNextPendingTrip(const picking_plan* plan) const;

  // Displays the next trip of an assigned plan in Module 6 console format
  void displayTripExecutionHeader(const picking_plan* plan, const planned_trip* trip) const;

  // Validates routes, battery (+10% reserve), capacity, and rack reservations before mutating data
  bool validateTripExecution(const picking_plan* plan, const planned_trip* trip,
                             const warehouse& w, const inventory& inv,
                             const fleet_manager& fleet, const order_manager& om,
                             string& out_reason) const;

  // Executes the next uncompleted trip (collects racks, deducts stock, moves robot, delivers to packing)
  bool executeNextTrip(const string& order_id, warehouse& w, inventory& inv,
                       fleet_manager& fleet, order_manager& om);

  // Re-runs Dijkstra on all uncompleted trips of the plan
  bool recalculatePlanRoutes(const string& order_id, warehouse& w, fleet_manager& fleet);

  // Releases uncollected reservations, frees robot, returns order to front of pending queue
  bool cancelAssignment(const string& order_id, inventory& inv,
                        fleet_manager& fleet, order_manager& om);

  // Interactive console loop for executing an assigned task one trip at a time
  void runExecutionConsole(const string& order_id, warehouse& w, inventory& inv,
                           fleet_manager& fleet, order_manager& om);
};
