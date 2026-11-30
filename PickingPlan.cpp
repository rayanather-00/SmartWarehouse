#include "PickingPlan.h"

#include <climits>
#include <iomanip>
#include <iostream>

using namespace std;

// Helper struct used internally while simulating rack allocations before user confirmation
struct temp_rack_pick {
  string rack_id;
  string location_id;
  string product_id;
  int quantity;
  int unit_weight;
};

struct temp_rack_group {
  string rack_id;
  string location_id;
  linkedList<temp_rack_pick*> picks;
};

static void clear_temp_groups(linkedList<temp_rack_group*>& groups) {
  list_node<temp_rack_group*>* gcurr = groups.head;
  while (gcurr != nullptr) {
    list_node<temp_rack_pick*>* pcurr = gcurr->data->picks.head;
    while (pcurr != nullptr) {
      delete pcurr->data;
      pcurr = pcurr->next;
    }
    gcurr->data->picks.clear();
    delete gcurr->data;
    gcurr = gcurr->next;
  }
  groups.clear();
}

static void add_pick_to_groups(linkedList<temp_rack_group*>& groups,
                               const string& rack_id,
                               const string& location_id,
                               const string& product_id,
                               int qty,
                               int unit_weight) {
  list_node<temp_rack_group*>* gcurr = groups.head;
  temp_rack_group* target = nullptr;
  while (gcurr != nullptr) {
    if (gcurr->data->rack_id == rack_id) {
      target = gcurr->data;
      break;
    }
    gcurr = gcurr->next;
  }

  if (target == nullptr) {
    target = new temp_rack_group();
    target->rack_id = rack_id;
    target->location_id = location_id;
    groups.insert_back(target);
  }

  // Merge if same product already present on this rack
  list_node<temp_rack_pick*>* pcurr = target->picks.head;
  while (pcurr != nullptr) {
    if (pcurr->data->product_id == product_id) {
      pcurr->data->quantity += qty;
      return;
    }
    pcurr = pcurr->next;
  }

  temp_rack_pick* pick = new temp_rack_pick();
  pick->rack_id = rack_id;
  pick->location_id = location_id;
  pick->product_id = product_id;
  pick->quantity = qty;
  pick->unit_weight = unit_weight;
  target->picks.insert_back(pick);
}

// Mirrors Module 2's deterministic rack tie-break:
// smaller distance -> larger available quantity -> smaller RackID
static bool is_better_simulated_rack(int dist, rack_entry* cand, int best_dist, rack_entry* best) {
  if (best == nullptr) {
    return true;
  }
  if (dist < best_dist) {
    return true;
  }
  if (dist == best_dist) {
    if (cand->get_available_quantity() > best->get_available_quantity()) {
      return true;
    }
    if (cand->get_available_quantity() == best->get_available_quantity() &&
        cand->rack_id < best->rack_id) {
      return true;
    }
  }
  return false;
}

// Simulates Module 2 allocate_nearest_rack without mutating inventory
static bool simulate_product_allocation(avl_node* product,
                                        int needed_qty,
                                        const string& source_loc,
                                        warehouse& w,
                                        linkedList<temp_rack_group*>& groups) {
  if (product == nullptr || needed_qty <= 0) {
    return false;
  }

  // Track temporary remaining available per rack pointer so we don't double-use in simulation
  int rack_count = product->racks.get_size();
  if (rack_count == 0) {
    return false;
  }

  rack_entry** rack_ptrs = new rack_entry*[rack_count];
  int* sim_avail = new int[rack_count];

  list_node<rack_entry*>* curr = product->racks.head;
  for (int i = 0; i < rack_count; i++) {
    rack_ptrs[i] = curr->data;
    sim_avail[i] = curr->data->get_available_quantity();
    curr = curr->next;
  }

  int remaining = needed_qty;
  bool ok = true;

  while (remaining > 0) {
    int best_full_idx = -1;
    int best_full_dist = INT_MAX;
    int best_any_idx = -1;
    int best_any_dist = INT_MAX;

    for (int i = 0; i < rack_count; i++) {
      if (sim_avail[i] <= 0) {
        continue;
      }
      location* rloc = w.searchLocation(rack_ptrs[i]->location_id);
      if (rloc == nullptr || rloc->type != "RACK") {
        continue;
      }

      linkedList<string> temp_route;
      int dist = w.findShortestRoute(source_loc, rack_ptrs[i]->location_id, temp_route);
      temp_route.clear();

      if (dist != -1) {
        if (sim_avail[i] >= remaining) {
          if (best_full_idx == -1 ||
              is_better_simulated_rack(dist, rack_ptrs[i], best_full_dist, rack_ptrs[best_full_idx])) {
            best_full_idx = i;
            best_full_dist = dist;
          }
        }
        if (best_any_idx == -1 ||
            is_better_simulated_rack(dist, rack_ptrs[i], best_any_dist, rack_ptrs[best_any_idx])) {
          best_any_idx = i;
          best_any_dist = dist;
        }
      }
    }

    int chosen_idx = (best_full_idx != -1) ? best_full_idx : best_any_idx;
    if (chosen_idx == -1) {
      ok = false;
      break;
    }

    int take = sim_avail[chosen_idx];
    if (take > remaining) {
      take = remaining;
    }

    sim_avail[chosen_idx] -= take;
    remaining -= take;

    add_pick_to_groups(groups,
                       rack_ptrs[chosen_idx]->rack_id,
                       rack_ptrs[chosen_idx]->location_id,
                       product->product_id,
                       take,
                       product->unit_weight);
  }

  delete[] rack_ptrs;
  delete[] sim_avail;
  return ok;
}

void picking_planner::destroyPlan(picking_plan* plan) {
  if (plan == nullptr) {
    return;
  }

  list_node<planned_trip*>* tcurr = plan->trips.head;
  while (tcurr != nullptr) {
    planned_trip* trip = tcurr->data;

    list_node<planned_stop*>* scurr = trip->stops.head;
    while (scurr != nullptr) {
      delete scurr->data;
      scurr = scurr->next;
    }
    trip->stops.clear();

    list_node<planned_leg*>* lcurr = trip->legs.head;
    while (lcurr != nullptr) {
      lcurr->data->route.clear();
      delete lcurr->data;
      lcurr = lcurr->next;
    }
    trip->legs.clear();

    delete trip;
    tcurr = tcurr->next;
  }
  plan->trips.clear();
  delete plan;
}

double picking_planner::computeLegBattery(int distance, double rate, int carried_weight, int max_capacity) {
  if (distance <= 0 || max_capacity <= 0) {
    return 0.0;
  }
  return distance * rate * (1.0 + 0.5 * ((double)carried_weight / (double)max_capacity));
}

bool picking_planner::findNearestPackingStation(warehouse& w,
                                                const string& from_loc,
                                                string& out_packing_id,
                                                int& out_dist) {
  out_packing_id = "";
  out_dist = -1;

  const linkedList<location*>& locs = w.getLocations();
  list_node<location*>* curr = locs.head;

  while (curr != nullptr) {
    location* loc = curr->data;
    if (loc->type == "PACKING") {
      linkedList<string> temp_route;
      int dist = w.findShortestRoute(from_loc, loc->id, temp_route);
      temp_route.clear();

      if (dist != -1) {
        if (out_dist == -1 || dist < out_dist ||
            (dist == out_dist && loc->id < out_packing_id)) {
          out_dist = dist;
          out_packing_id = loc->id;
        }
      }
    }
    curr = curr->next;
  }

  return (out_dist != -1);
}

bool picking_planner::checkOrderStock(customer_order* ord,
                                      inventory& inv,
                                      bool allow_partial,
                                      bool& out_is_partial,
                                      bool verbose) {
  out_is_partial = false;
  if (ord == nullptr || ord->items.is_empty()) {
    if (verbose) {
      cout << "Order has no items.\n";
    }
    return false;
  }

  bool any_planned = false;
  bool all_full = true;

  list_node<order_item>* curr = ord->items.head;
  while (curr != nullptr) {
    int remaining = curr->data.required_qty - curr->data.delivered_qty;
    if (remaining > 0) {
      avl_node* prod = inv.search_product(curr->data.product_id);
      if (prod == nullptr) {
        if (verbose) {
          cout << "Shortage on order " << ord->order_id << ": product "
               << curr->data.product_id << " does not exist.\n";
        }
        return false;
      }

      int avail = inv.get_available_stock(curr->data.product_id);
      if (avail < remaining) {
        all_full = false;
        if (verbose) {
          cout << "Stock shortage for order " << ord->order_id
               << " (" << curr->data.product_id << "): needed " << remaining
               << ", available " << avail << ".\n";
        }
        if (!allow_partial) {
          return false;
        }
        if (avail > 0) {
          any_planned = true;
        }
      }
      else {
        any_planned = true;
      }
    }
    curr = curr->next;
  }

  if (!any_planned) {
    if (verbose) {
      cout << "Order " << ord->order_id << " has no available stock to reserve.\n";
    }
    return false;
  }

  out_is_partial = !all_full;
  return true;
}

// Helper to append a stop or merge into the last stop if same rack + product in the same trip
static void add_unit_to_trip(planned_trip* trip, temp_rack_pick* pick) {
  planned_stop* last = (trip->stops.tail != nullptr) ? trip->stops.tail->data : nullptr;
  if (last != nullptr && last->rack_id == pick->rack_id && last->product_id == pick->product_id) {
    last->quantity += 1;
  }
  else {
    trip->stops.insert_back(
        new planned_stop(pick->rack_id, pick->location_id, pick->product_id, 1, pick->unit_weight));
  }
  trip->total_weight += pick->unit_weight;
}

// Builds legs and computes total distance + battery for one finalized trip
static bool finalize_trip_routes(planned_trip* trip, robot* r, warehouse& w) {
  if (trip == nullptr || trip->stops.is_empty()) {
    return false;
  }

  string curr_loc = trip->start_location;
  int curr_weight = 0;
  trip->total_distance = 0;
  trip->estimated_battery = 0.0;

  list_node<planned_stop*>* scurr = trip->stops.head;
  while (scurr != nullptr) {
    planned_stop* st = scurr->data;
    if (st->location_id != curr_loc) {
      planned_leg* leg = new planned_leg();
      leg->from_location = curr_loc;
      leg->to_location = st->location_id;
      leg->carried_weight = curr_weight;
      leg->distance = w.findShortestRoute(curr_loc, st->location_id, leg->route);

      if (leg->distance == -1) {
        leg->route.clear();
        delete leg;
        return false;
      }

      leg->battery_cost = picking_planner::computeLegBattery(
          leg->distance, r->get_battery_rate(), leg->carried_weight, r->max_capacity);

      trip->legs.insert_back(leg);
      trip->total_distance += leg->distance;
      trip->estimated_battery += leg->battery_cost;
      curr_loc = st->location_id;
    }

    curr_weight += st->quantity * st->unit_weight;
    scurr = scurr->next;
  }

  // Final leg of trip: last pickup -> nearest PACKING station
  string pack_loc;
  int pack_dist = -1;
  if (!picking_planner::findNearestPackingStation(w, curr_loc, pack_loc, pack_dist)) {
    return false;
  }

  trip->destination_packing_location = pack_loc;

  planned_leg* pack_leg = new planned_leg();
  pack_leg->from_location = curr_loc;
  pack_leg->to_location = pack_loc;
  pack_leg->carried_weight = curr_weight;
  pack_leg->distance = w.findShortestRoute(curr_loc, pack_loc, pack_leg->route);

  if (pack_leg->distance == -1) {
    pack_leg->route.clear();
    delete pack_leg;
    return false;
  }

  pack_leg->battery_cost = picking_planner::computeLegBattery(
      pack_leg->distance, r->get_battery_rate(), pack_leg->carried_weight, r->max_capacity);

  trip->legs.insert_back(pack_leg);
  trip->total_distance += pack_leg->distance;
  trip->estimated_battery += pack_leg->battery_cost;

  return true;
}

picking_plan* picking_planner::buildPlanForRobot(customer_order* ord,
                                                 robot* r,
                                                 warehouse& w,
                                                 inventory& inv,
                                                 bool allow_partial,
                                                 string& out_fail_reason) {
  out_fail_reason = "";
  if (ord == nullptr || r == nullptr) {
    out_fail_reason = "Invalid order or robot.";
    return nullptr;
  }

  // 1. Check total order weight & heaviest single unit weight for robot eligibility
  int total_order_weight = 0;
  int max_unit_weight = 0;
  bool is_partial = false;

  linkedList<temp_rack_group*> groups;

  list_node<order_item>* icurr = ord->items.head;
  while (icurr != nullptr) {
    int remaining = icurr->data.required_qty - icurr->data.delivered_qty;
    if (remaining > 0) {
      avl_node* prod = inv.search_product(icurr->data.product_id);
      if (prod == nullptr) {
        clear_temp_groups(groups);
        out_fail_reason = "Product not found in inventory.";
        return nullptr;
      }

      int avail = inv.get_available_stock(icurr->data.product_id);
      int qty_to_plan = remaining;
      if (avail < remaining) {
        if (!allow_partial) {
          clear_temp_groups(groups);
          out_fail_reason = "Stock shortage.";
          return nullptr;
        }
        qty_to_plan = avail;
        is_partial = true;
      }

      if (qty_to_plan > 0) {
        total_order_weight += qty_to_plan * prod->unit_weight;
        if (prod->unit_weight > max_unit_weight) {
          max_unit_weight = prod->unit_weight;
        }
      }
    }
    icurr = icurr->next;
  }

  if (total_order_weight == 0) {
    clear_temp_groups(groups);
    out_fail_reason = "Nothing left to pick.";
    return nullptr;
  }

  if (!r->is_eligible_for_order(total_order_weight, max_unit_weight)) {
    clear_temp_groups(groups);
    out_fail_reason = "eligibility";
    return nullptr;
  }

  if (r->max_capacity < max_unit_weight) {
    clear_temp_groups(groups);
    out_fail_reason = "capacity";
    return nullptr;
  }

  // 2. Heuristic Step 1: Allocate stock to racks using Module 2 rule from robot's current location
  icurr = ord->items.head;
  while (icurr != nullptr) {
    int remaining = icurr->data.required_qty - icurr->data.delivered_qty;
    if (remaining > 0) {
      avl_node* prod = inv.search_product(icurr->data.product_id);
      int avail = inv.get_available_stock(icurr->data.product_id);
      int qty_to_plan = (avail < remaining) ? avail : remaining;

      if (qty_to_plan > 0) {
        if (!simulate_product_allocation(prod, qty_to_plan, r->current_location, w, groups)) {
          clear_temp_groups(groups);
          out_fail_reason = "reachability";
          return nullptr;
        }
      }
    }
    icurr = icurr->next;
  }

  // 3. Heuristic Step 2: Build visit sequence (nearest reachable rack from previous stop; tie -> smaller RackID)
  int num_racks = groups.get_size();
  temp_rack_group** rack_arr = new temp_rack_group*[num_racks];
  bool* visited = new bool[num_racks];

  list_node<temp_rack_group*>* gcurr = groups.head;
  for (int i = 0; i < num_racks; i++) {
    rack_arr[i] = gcurr->data;
    visited[i] = false;
    gcurr = gcurr->next;
  }

  linkedList<temp_rack_group*> visit_sequence;
  string cur_loc = r->current_location;

  for (int step = 0; step < num_racks; step++) {
    int best_idx = -1;
    int best_dist = INT_MAX;

    for (int i = 0; i < num_racks; i++) {
      if (visited[i]) {
        continue;
      }
      linkedList<string> temp_route;
      int dist = w.findShortestRoute(cur_loc, rack_arr[i]->location_id, temp_route);
      temp_route.clear();

      if (dist != -1) {
        if (best_idx == -1 || dist < best_dist ||
            (dist == best_dist && rack_arr[i]->rack_id < rack_arr[best_idx]->rack_id)) {
          best_idx = i;
          best_dist = dist;
        }
      }
    }

    if (best_idx == -1) {
      delete[] rack_arr;
      delete[] visited;
      visit_sequence.clear();
      clear_temp_groups(groups);
      out_fail_reason = "reachability";
      return nullptr;
    }

    visited[best_idx] = true;
    visit_sequence.insert_back(rack_arr[best_idx]);
    cur_loc = rack_arr[best_idx]->location_id;
  }

  delete[] rack_arr;
  delete[] visited;

  // 4. Heuristic Step 3 & 4: Split visit sequence into trips (whole units up to max_capacity)
  picking_plan* plan = new picking_plan();
  plan->order_id = ord->order_id;
  plan->robot_id = r->id;
  plan->is_partial_shortage = is_partial;

  int trip_num = 1;
  planned_trip* curr_trip = new planned_trip();
  curr_trip->trip_number = trip_num;
  curr_trip->start_location = r->current_location;

  list_node<temp_rack_group*>* vcurr = visit_sequence.head;
  while (vcurr != nullptr) {
    list_node<temp_rack_pick*>* pcurr = vcurr->data->picks.head;
    while (pcurr != nullptr) {
      temp_rack_pick* pick = pcurr->data;
      int units_left = pick->quantity;

      while (units_left > 0) {
        if (curr_trip->total_weight + pick->unit_weight <= r->max_capacity) {
          add_unit_to_trip(curr_trip, pick);
          units_left--;
        }
        else {
          // Trip is full: finalize route to nearest packing station and start next trip
          if (!finalize_trip_routes(curr_trip, r, w)) {
            delete curr_trip;
            visit_sequence.clear();
            clear_temp_groups(groups);
            destroyPlan(plan);
            out_fail_reason = "reachability";
            return nullptr;
          }

          string next_start = curr_trip->destination_packing_location;
          plan->trips.insert_back(curr_trip);
          plan->total_distance += curr_trip->total_distance;
          plan->total_estimated_battery += curr_trip->estimated_battery;
          plan->total_weight += curr_trip->total_weight;

          trip_num++;
          curr_trip = new planned_trip();
          curr_trip->trip_number = trip_num;
          curr_trip->start_location = next_start;
        }
      }

      pcurr = pcurr->next;
    }
    vcurr = vcurr->next;
  }

  // Finalize last trip
  if (!curr_trip->stops.is_empty()) {
    if (!finalize_trip_routes(curr_trip, r, w)) {
      delete curr_trip;
      visit_sequence.clear();
      clear_temp_groups(groups);
      destroyPlan(plan);
      out_fail_reason = "reachability";
      return nullptr;
    }

    plan->trips.insert_back(curr_trip);
    plan->total_distance += curr_trip->total_distance;
    plan->total_estimated_battery += curr_trip->estimated_battery;
    plan->total_weight += curr_trip->total_weight;
  }
  else {
    delete curr_trip;
  }

  visit_sequence.clear();
  clear_temp_groups(groups);

  plan->total_trips = plan->trips.get_size();

  // 5. Safety reserve check: battery >= total_estimated_consumption + 10%
  if (r->battery < plan->total_estimated_battery + 10.0) {
    destroyPlan(plan);
    out_fail_reason = "battery";
    return nullptr;
  }

  plan->valid = true;
  return plan;
}

bool picking_planner::generatePlanForOrder(customer_order* ord,
                                           warehouse& w,
                                           inventory& inv,
                                           fleet_manager& fleet,
                                           bool allow_partial,
                                           picking_plan*& out_plan) {
  out_plan = nullptr;
  if (ord == nullptr) {
    cout << "Order not found.\n";
    return false;
  }
  if (ord->status != "Pending") {
    cout << "Order " << ord->order_id << " cannot be planned (Status: " << ord->status << ").\n";
    return false;
  }

  bool is_partial = false;
  if (!checkOrderStock(ord, inv, allow_partial, is_partial, true)) {
    return false;
  }

  bool any_available = false;
  bool any_eligible = false;
  bool any_capacity_ok = false;
  bool any_battery_fail = false;
  bool any_reachability_fail = false;

  picking_plan* best_plan = nullptr;

  list_node<robot*>* curr = fleet.robots.head;
  while (curr != nullptr) {
    robot* r = curr->data;
    if (r->status == "Available") {
      any_available = true;
      string fail_reason;
      picking_plan* cand = buildPlanForRobot(ord, r, w, inv, allow_partial, fail_reason);

      if (cand != nullptr && cand->valid) {
        any_eligible = true;
        any_capacity_ok = true;

        // Robot Selection Rule:
        // 1. Fewest trips
        // 2. Smallest total travel distance
        // 3. Smallest RobotID
        bool is_better = false;
        if (best_plan == nullptr) {
          is_better = true;
        }
        else if (cand->total_trips < best_plan->total_trips) {
          is_better = true;
        }
        else if (cand->total_trips == best_plan->total_trips &&
                 cand->total_distance < best_plan->total_distance) {
          is_better = true;
        }
        else if (cand->total_trips == best_plan->total_trips &&
                 cand->total_distance == best_plan->total_distance &&
                 cand->robot_id < best_plan->robot_id) {
          is_better = true;
        }

        if (is_better) {
          destroyPlan(best_plan);
          best_plan = cand;
        }
        else {
          destroyPlan(cand);
        }
      }
      else {
        if (fail_reason == "battery") {
          any_eligible = true;
          any_capacity_ok = true;
          any_battery_fail = true;
        }
        else if (fail_reason == "reachability") {
          any_eligible = true;
          any_capacity_ok = true;
          any_reachability_fail = true;
        }
        else if (fail_reason == "capacity") {
          any_eligible = true;
        }
      }
    }
    curr = curr->next;
  }

  if (best_plan == nullptr) {
    cout << "No feasible robot found for order " << ord->order_id << ": ";
    if (!any_available) {
      cout << "no Available robots in fleet.\n";
    }
    else if (!any_eligible) {
      cout << "no Available robot passes type eligibility rule.\n";
    }
    else if (!any_capacity_ok) {
      cout << "no eligible robot can carry the heaviest unit.\n";
    }
    else if (any_battery_fail) {
      cout << "insufficient battery (must cover estimated consumption + 10% safety reserve). "
           << "Suggestion: send robot(s) to charging station.\n";
    }
    else if (any_reachability_fail) {
      cout << "required rack or packing station is unreachable.\n";
    }
    else {
      cout << "planning failed.\n";
    }
    return false;
  }

  out_plan = best_plan;
  return true;
}

customer_order* picking_planner::selectNextEligiblePendingOrder(order_manager& om,
                                                                warehouse& w,
                                                                inventory& inv,
                                                                fleet_manager& fleet,
                                                                picking_plan*& out_plan) {
  out_plan = nullptr;
  if (om.pending_queue.is_empty()) {
    cout << "No pending orders in the queue.\n";
    return nullptr;
  }

  // Scan front-to-rear without removing skipped orders
  pending_queue_node* qcurr = om.pending_queue.front;
  while (qcurr != nullptr) {
    customer_order* ord = qcurr->order;
    if (ord != nullptr && ord->status == "Pending") {
      picking_plan* plan = nullptr;
      if (generatePlanForOrder(ord, w, inv, fleet, false, plan)) {
        out_plan = plan;
        return ord;
      }
      cout << "Skipping order " << ord->order_id << " (keeping its position in queue).\n";
    }
    qcurr = qcurr->next;
  }

  cout << "No pending order in the queue can currently be fulfilled.\n";
  return nullptr;
}

void picking_planner::displayPlan(const picking_plan* plan) {
  if (plan == nullptr || !plan->valid) {
    cout << "No valid picking plan to display.\n";
    return;
  }

  cout << "\n=====================================\n";
  cout << "          PICKING PLAN\n";
  cout << "=====================================\n";
  cout << "Order ID: " << plan->order_id;
  if (plan->is_partial_shortage) {
    cout << " [PARTIAL SHORTAGE RESERVATION]";
  }
  cout << "\nAssigned Robot: " << plan->robot_id << endl;
  cout << "Total Trips: " << plan->total_trips << endl;

  list_node<planned_trip*>* tcurr = plan->trips.head;
  while (tcurr != nullptr) {
    planned_trip* trip = tcurr->data;
    cout << "\nTrip " << trip->trip_number << ":\n";
    cout << "Start: " << trip->start_location << endl;

    list_node<planned_stop*>* scurr = trip->stops.head;
    while (scurr != nullptr) {
      planned_stop* st = scurr->data;
      cout << "  Visit Rack " << st->rack_id << " (" << st->location_id << ")\n";
      cout << "  Collect " << st->product_id << ": " << st->quantity
           << " units (" << (st->quantity * st->unit_weight) << " kg)\n";
      scurr = scurr->next;
    }

    cout << "Destination: Packing Station " << trip->destination_packing_location << endl;

    cout << "Routes:\n";
    list_node<planned_leg*>* lcurr = trip->legs.head;
    while (lcurr != nullptr) {
      planned_leg* leg = lcurr->data;
      cout << "  ";
      list_node<string>* rcurr = leg->route.head;
      while (rcurr != nullptr) {
        cout << rcurr->data;
        if (rcurr->next != nullptr) {
          cout << " -> ";
        }
        rcurr = rcurr->next;
      }
      cout << " (dist: " << leg->distance
           << ", weight: " << leg->carried_weight << " kg"
           << ", battery: " << fixed << setprecision(1) << leg->battery_cost << "%)\n";
      lcurr = lcurr->next;
    }

    cout << "Trip Distance: " << trip->total_distance << " units\n";
    cout << "Trip Weight: " << trip->total_weight << " kg\n";
    cout << "Estimated Trip Battery: " << fixed << setprecision(1) << trip->estimated_battery << "%\n";

    tcurr = tcurr->next;
  }

  cout << "\nTotal Estimated Distance: " << plan->total_distance << " units\n";
  cout << "Total Weight: " << plan->total_weight << " kg\n";
  cout << "Total Estimated Battery Consumption: "
       << fixed << setprecision(1) << plan->total_estimated_battery << "%\n";
  cout << "=====================================\n";
}

bool picking_planner::confirmAndAssignPlan(picking_plan* plan,
                                           order_manager& om,
                                           inventory& inv,
                                           fleet_manager& fleet,
                                           warehouse& w) {
  if (plan == nullptr || !plan->valid) {
    return false;
  }

  customer_order* ord = om.search_order(plan->order_id);
  robot* r = fleet.searchRobot(plan->robot_id);
  if (ord == nullptr || r == nullptr) {
    cout << "Order or robot no longer exists.\n";
    return false;
  }
  if (ord->status != "Pending" || r->status != "Available") {
    cout << "Order or robot is no longer eligible for assignment.\n";
    return false;
  }
  if (r->battery < plan->total_estimated_battery + 10.0) {
    cout << "Robot battery no longer meets the 10% safety reserve.\n";
    return false;
  }

  // Reserve all-or-nothing per product using Module 2 allocation from robot's current location
  list_node<order_item>* icurr = ord->items.head;
  while (icurr != nullptr) {
    int remaining = icurr->data.required_qty - icurr->data.delivered_qty;
    if (remaining > 0) {
      int avail = inv.get_available_stock(icurr->data.product_id);
      int qty_to_reserve = remaining;
      if (avail < remaining) {
        if (!plan->is_partial_shortage) {
          inv.release_reservations(ord->order_id);
          cout << "Reservation failed (stock changed): rolled back all reservations.\n";
          return false;
        }
        qty_to_reserve = avail;
      }

      if (qty_to_reserve > 0) {
        if (!inv.allocate_nearest_rack(icurr->data.product_id, ord->order_id,
                                       qty_to_reserve, r->current_location, w)) {
          inv.release_reservations(ord->order_id);
          cout << "Reservation failed for " << icurr->data.product_id
               << ": rolled back all reservations.\n";
          return false;
        }
      }
    }
    icurr = icurr->next;
  }

  // Order becomes Reserved first, then robot + order become Assigned
  if (!om.mark_reserved(ord->order_id)) {
    inv.release_reservations(ord->order_id);
    return false;
  }

  if (!fleet.assignRobot(r->id, ord->order_id)) {
    inv.release_reservations(ord->order_id);
    ord->status = "Pending";
    om.pending_queue.push_front(ord);
    return false;
  }

  if (!om.mark_assigned(ord->order_id, r->id)) {
    fleet.releaseRobot(r->id);
    inv.release_reservations(ord->order_id);
    ord->status = "Pending";
    om.pending_queue.push_front(ord);
    return false;
  }

  cout << "Plan confirmed: inventory reserved and robot " << r->id
       << " assigned to order " << ord->order_id << ".\n";
  return true;
}
