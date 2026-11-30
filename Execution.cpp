#include "Execution.h"

#include <iomanip>
#include <iostream>

using namespace std;

static double compute_remaining_battery(const picking_plan* plan) {
  if (plan == nullptr) {
    return 0.0;
  }
  double rem = 0.0;
  list_node<planned_trip*>* tcurr = plan->trips.head;
  while (tcurr != nullptr) {
    if (!tcurr->data->completed) {
      rem += tcurr->data->estimated_battery;
    }
    tcurr = tcurr->next;
  }
  return rem;
}

void execution_manager::addPlan(picking_plan* plan) {
  if (plan == nullptr) {
    return;
  }
  if (searchPlanByOrder(plan->order_id) != nullptr) {
    removePlan(plan->order_id);
  }
  active_plans.insert_back(plan);
}

picking_plan* execution_manager::searchPlanByOrder(const string& order_id) const {
  list_node<picking_plan*>* curr = active_plans.head;
  while (curr != nullptr) {
    if (curr->data->order_id == order_id) {
      return curr->data;
    }
    curr = curr->next;
  }
  return nullptr;
}

bool execution_manager::removePlan(const string& order_id) {
  list_node<picking_plan*>* prev = nullptr;
  list_node<picking_plan*>* curr = active_plans.head;

  while (curr != nullptr) {
    if (curr->data->order_id == order_id) {
      picking_plan* target = curr->data;
      active_plans.remove_node(prev, curr);
      picking_planner::destroyPlan(target);
      return true;
    }
    prev = curr;
    curr = curr->next;
  }
  return false;
}

void execution_manager::displayActivePlans() const {
  if (active_plans.is_empty()) {
    cout << "No active assigned picking plans.\n";
    return;
  }

  list_node<picking_plan*>* curr = active_plans.head;
  while (curr != nullptr) {
    picking_plan* p = curr->data;
    int done = 0;
    list_node<planned_trip*>* tcurr = p->trips.head;
    while (tcurr != nullptr) {
      if (tcurr->data->completed) {
        done++;
      }
      tcurr = tcurr->next;
    }
    cout << "Order: " << p->order_id
         << " | Robot: " << p->robot_id
         << " | Trips completed: " << done << "/" << p->total_trips << endl;
    curr = curr->next;
  }
}

planned_trip* execution_manager::getNextPendingTrip(const picking_plan* plan) const {
  if (plan == nullptr) {
    return nullptr;
  }
  list_node<planned_trip*>* curr = plan->trips.head;
  while (curr != nullptr) {
    if (!curr->data->completed) {
      return curr->data;
    }
    curr = curr->next;
  }
  return nullptr;
}

void execution_manager::displayTripExecutionHeader(const picking_plan* plan,
                                                   const planned_trip* trip) const {
  if (plan == nullptr || trip == nullptr) {
    return;
  }

  cout << "\n=====================================\n";
  cout << "        EXECUTE PICKING TASK\n";
  cout << "=====================================\n";
  cout << "Order ID: " << plan->order_id << endl;
  cout << "Assigned Robot: " << plan->robot_id << endl;

  cout << "\nTrip " << trip->trip_number << ":\n";
  cout << "Start: " << trip->start_location << endl;

  list_node<planned_stop*>* scurr = trip->stops.head;
  while (scurr != nullptr) {
    planned_stop* st = scurr->data;
    cout << "\nVisit Rack " << st->rack_id << " (" << st->location_id << ")";
    if (st->collected) {
      cout << " [COLLECTED]";
    }
    cout << "\nCollect " << st->product_id << ": " << st->quantity << " units\n";
    scurr = scurr->next;
  }

  cout << "\nDestination: Packing Station " << trip->destination_packing_location << endl;
  cout << "\nTotal Distance: " << trip->total_distance << " units\n";
  cout << "Total Weight: " << trip->total_weight << " kg\n";
  cout << "Estimated Battery Consumption: "
       << fixed << setprecision(1) << trip->estimated_battery << "%\n";
}

bool execution_manager::validateTripExecution(const picking_plan* plan,
                                              const planned_trip* trip,
                                              const warehouse& w,
                                              const inventory& inv,
                                              const fleet_manager& fleet,
                                              const order_manager& om,
                                              string& out_reason) const {
  out_reason = "";

  if (plan == nullptr || trip == nullptr) {
    out_reason = "Invalid plan or trip.";
    return false;
  }
  if (trip->completed) {
    out_reason = "This trip has already been completed.";
    return false;
  }

  customer_order* ord = om.search_order(plan->order_id);
  robot* r = fleet.searchRobot(plan->robot_id);
  if (ord == nullptr || r == nullptr) {
    out_reason = "Order or assigned robot no longer exists.";
    return false;
  }
  if (ord->status != "Assigned" && ord->status != "Partially Fulfilled") {
    out_reason = "Order status (" + ord->status + ") is not valid for execution.";
    return false;
  }
  if (r->status != "Assigned" || r->assigned_task != plan->order_id) {
    out_reason = "Robot " + r->id + " is no longer assigned to order " + plan->order_id + ".";
    return false;
  }
  if (r->current_location != trip->start_location) {
    out_reason = "Robot is at " + r->current_location +
                 ", expected start location " + trip->start_location + ".";
    return false;
  }

  // 1. Validate that every pathway along all legs of this trip is still OPEN
  list_node<planned_leg*>* lcurr = trip->legs.head;
  while (lcurr != nullptr) {
    if (!w.isRouteOpen(lcurr->data->route)) {
      out_reason = "A pathway on the planned route (" + lcurr->data->from_location +
                   " -> " + lcurr->data->to_location +
                   ") is blocked or removed. Please Recalculate Route.";
      return false;
    }
    lcurr = lcurr->next;
  }

  // 2. Validate robot capacity
  if (trip->total_weight > r->max_capacity) {
    out_reason = "Trip weight exceeds robot carrying capacity.";
    return false;
  }

  // 3. Validate robot battery covers remaining plan consumption + 10% safety reserve
  double rem_battery = compute_remaining_battery(plan);
  if (r->battery < rem_battery + 10.0) {
    out_reason = "Insufficient battery for remaining plan plus 10% safety reserve.";
    return false;
  }

  // 4. Validate stock and reservations for every uncollected stop (prevent double deduction)
  list_node<planned_stop*>* scurr = trip->stops.head;
  while (scurr != nullptr) {
    planned_stop* st = scurr->data;
    if (st->collected) {
      out_reason = "Stop for " + st->product_id + " at " + st->rack_id + " was already collected.";
      return false;
    }
    if (!inv.verify_rack_reservation(st->product_id, st->rack_id, plan->order_id, st->quantity)) {
      out_reason = "Stock/reservation mismatch for " + st->product_id + " at rack " + st->rack_id + ".";
      return false;
    }
    scurr = scurr->next;
  }

  return true;
}

bool execution_manager::executeNextTrip(const string& order_id,
                                        warehouse& w,
                                        inventory& inv,
                                        fleet_manager& fleet,
                                        order_manager& om) {
  picking_plan* plan = searchPlanByOrder(order_id);
  if (plan == nullptr) {
    cout << "No active picking plan found for order " << order_id << ".\n";
    return false;
  }

  planned_trip* trip = getNextPendingTrip(plan);
  if (trip == nullptr) {
    cout << "All trips for order " << order_id << " are already completed.\n";
    return false;
  }

  // Validate ALL checks first before applying ANY mutation
  string reason;
  if (!validateTripExecution(plan, trip, w, inv, fleet, om, reason)) {
    cout << "Trip execution aborted: " << reason << endl;
    return false;
  }

  customer_order* ord = om.search_order(plan->order_id);
  robot* r = fleet.searchRobot(plan->robot_id);

  // Mark trip started on first trip
  if (!ord->trip_started) {
    om.mark_trip_started(ord->order_id);
  }

  // Apply stock collection & delivery per stop
  list_node<planned_stop*>* scurr = trip->stops.head;
  while (scurr != nullptr) {
    planned_stop* st = scurr->data;
    if (!st->collected) {
      inv.deduct_rack_reservation(st->product_id, st->rack_id, plan->order_id, st->quantity);
      st->collected = true;
      om.record_product_collection(plan->order_id, st->product_id, st->quantity);
      cout << "Collected & delivered " << st->quantity << " x " << st->product_id
           << " from " << st->rack_id << ".\n";
    }
    scurr = scurr->next;
  }

  // Update robot location and battery
  r->current_location = trip->destination_packing_location;
  r->battery -= trip->estimated_battery;
  if (r->battery < 0.0) {
    r->battery = 0.0;
  }
  trip->completed = true;

  cout << "Trip " << trip->trip_number << " completed! Robot " << r->id
       << " arrived at " << r->current_location
       << " | Battery remaining: " << fixed << setprecision(1) << r->battery << "%\n";
  cout << "Order " << ord->order_id << " status: " << ord->status << endl;

  // Release robot after final trip of the plan
  if (getNextPendingTrip(plan) == nullptr) {
    fleet.releaseRobot(r->id);
    ord->assigned_robot_id = "";
    cout << "Final trip completed. Robot " << r->id << " released.\n";
    removePlan(order_id);
  }

  return true;
}

bool execution_manager::recalculatePlanRoutes(const string& order_id,
                                              warehouse& w,
                                              fleet_manager& fleet) {
  picking_plan* plan = searchPlanByOrder(order_id);
  if (plan == nullptr) {
    cout << "No active picking plan found for order " << order_id << ".\n";
    return false;
  }

  robot* r = fleet.searchRobot(plan->robot_id);
  if (r == nullptr) {
    cout << "Assigned robot not found.\n";
    return false;
  }

  int new_plan_dist = 0;
  double new_plan_bat = 0.0;

  list_node<planned_trip*>* tcurr = plan->trips.head;
  while (tcurr != nullptr) {
    planned_trip* trip = tcurr->data;

    if (trip->completed) {
      new_plan_dist += trip->total_distance;
      new_plan_bat += trip->estimated_battery;
      tcurr = tcurr->next;
      continue;
    }

    int new_trip_dist = 0;
    double new_trip_bat = 0.0;

    list_node<planned_leg*>* lcurr = trip->legs.head;
    while (lcurr != nullptr) {
      planned_leg* leg = lcurr->data;
      linkedList<string> temp_route;
      int dist = w.findShortestRoute(leg->from_location, leg->to_location, temp_route);

      if (dist == -1) {
        temp_route.clear();
        cout << "Recalculation failed: location " << leg->to_location
             << " is unreachable from " << leg->from_location
             << " (Trip " << trip->trip_number << ").\n";
        cout << "Consider choosing 'Cancel Assignment' so the order can be re-planned.\n";
        return false;
      }

      leg->route.clear();
      list_node<string>* rnode = temp_route.head;
      while (rnode != nullptr) {
        leg->route.insert_back(rnode->data);
        rnode = rnode->next;
      }
      temp_route.clear();

      leg->distance = dist;
      leg->battery_cost = picking_planner::computeLegBattery(
          dist, r->get_battery_rate(), leg->carried_weight, r->max_capacity);

      new_trip_dist += leg->distance;
      new_trip_bat += leg->battery_cost;
      lcurr = lcurr->next;
    }

    trip->total_distance = new_trip_dist;
    trip->estimated_battery = new_trip_bat;
    new_plan_dist += new_trip_dist;
    new_plan_bat += new_trip_bat;

    tcurr = tcurr->next;
  }

  plan->total_distance = new_plan_dist;
  plan->total_estimated_battery = new_plan_bat;

  cout << "Routes recalculated successfully! Updated total distance: "
       << plan->total_distance << " units, estimated battery: "
       << fixed << setprecision(1) << plan->total_estimated_battery << "%.\n";
  return true;
}

bool execution_manager::cancelAssignment(const string& order_id,
                                         inventory& inv,
                                         fleet_manager& fleet,
                                         order_manager& om) {
  picking_plan* plan = searchPlanByOrder(order_id);
  customer_order* ord = om.search_order(order_id);
  if (plan == nullptr || ord == nullptr) {
    cout << "No active assignment found for order " << order_id << ".\n";
    return false;
  }

  // Release any reservations not yet collected (collected stops already deducted theirs)
  inv.release_reservations(order_id);

  // Free the assigned robot
  if (!plan->robot_id.empty()) {
    fleet.releaseRobot(plan->robot_id);
  }

  // Return order to Pending at the front of the pending queue; keep delivered items
  ord->assigned_robot_id = "";
  ord->trip_started = false;
  ord->status = "Pending";

  om.pending_queue.remove_by_id(order_id);
  om.pending_queue.push_front(ord);

  removePlan(order_id);
  cout << "Assignment cancelled for order " << order_id
       << ". Uncollected reservations released and order returned to front of queue.\n";
  return true;
}

void execution_manager::runExecutionConsole(const string& order_id,
                                            warehouse& w,
                                            inventory& inv,
                                            fleet_manager& fleet,
                                            order_manager& om) {
  while (true) {
    picking_plan* plan = searchPlanByOrder(order_id);
    if (plan == nullptr) {
      break;
    }

    planned_trip* trip = getNextPendingTrip(plan);
    if (trip == nullptr) {
      break;
    }

    displayTripExecutionHeader(plan, trip);
    cout << "\n1. Execute Trip\n";
    cout << "2. Recalculate Route\n";
    cout << "3. Cancel Assignment\n";
    cout << "4. Assign but not execute now\n";
    cout << "Enter choice: ";

    int choice;
    if (!(cin >> choice)) {
      cin.clear();
      cin.ignore(10000, '\n');
      cout << "Invalid input. Please enter 1-4.\n";
      continue;
    }

    if (choice == 1) {
      executeNextTrip(order_id, w, inv, fleet, om);
    }
    else if (choice == 2) {
      recalculatePlanRoutes(order_id, w, fleet);
    }
    else if (choice == 3) {
      cancelAssignment(order_id, inv, fleet, om);
      break;
    }
    else if (choice == 4) {
      cout << "Task for order " << order_id << " saved for later execution.\n";
      break;
    }
    else {
      cout << "Invalid choice. Please enter 1-4.\n";
    }
  }
}
