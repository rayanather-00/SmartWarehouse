#include "planning.h"

#include <climits>
#include <iomanip>

namespace {

struct rack_candidate_state {
  string product_id;
  string rack_id;
  string location_id;
  int remaining_planned_qty;
  int unit_weight;
};

struct packing_station_info {
  string location_id;
};

void collect_packing_stations(const warehouse& w,
                              linkedList<packing_station_info>& stations_out) {
  stations_out.clear();
  list_node<location*>* curr = w.locations.head;
  while (curr != nullptr) {
    if (curr->data != nullptr && curr->data->type == "PACKING") {
      packing_station_info info;
      info.location_id = curr->data->id;
      stations_out.insert_back(info);
    }
    curr = curr->next;
  }
}

string find_nearest_packing_station(const string& from_loc,
                                  warehouse& w,
                                  int& out_dist,
                                  linkedList<string>& out_path) {
  out_dist = INT_MAX;
  out_path.clear();
  string best_station = "";

  linkedList<packing_station_info> stations;
  collect_packing_stations(w, stations);

  list_node<packing_station_info>* st_node = stations.head;
  while (st_node != nullptr) {
    linkedList<string> candidate_path;
    int d = w.findShortestRoute(from_loc, st_node->data.location_id, candidate_path);
    if (d != -1) {
      if (d < out_dist || (d == out_dist && st_node->data.location_id < best_station)) {
        out_dist = d;
        best_station = st_node->data.location_id;
        out_path.clear();
        list_node<string>* p = candidate_path.head;
        while (p != nullptr) {
          out_path.insert_back(p->data);
          p = p->next;
        }
      }
    }
    candidate_path.clear();
    st_node = st_node->next;
  }

  stations.clear();
  return best_station;
}

void copy_route(const linkedList<string>& src, linkedList<string>& dst) {
  dst.clear();
  list_node<string>* curr = src.head;
  while (curr != nullptr) {
    dst.insert_back(curr->data);
    curr = curr->next;
  }
}

bool is_better_plan(const picking_plan& candidate, const picking_plan& current_best) {
  if (!current_best.feasible) {
    return candidate.feasible;
  }
  if (!candidate.feasible) {
    return false;
  }
  if (candidate.trip_count != current_best.trip_count) {
    return candidate.trip_count < current_best.trip_count;
  }
  if (candidate.total_distance != current_best.total_distance) {
    return candidate.total_distance < current_best.total_distance;
  }
  return candidate.robot_id < current_best.robot_id;
}

void copy_plan(const picking_plan& src, picking_plan& dst) {
  dst.clear();
  dst.feasible = src.feasible;
  dst.failure_reason = src.failure_reason;
  dst.suggest_charging = src.suggest_charging;
  dst.order_id = src.order_id;
  dst.robot_id = src.robot_id;
  dst.total_order_weight = src.total_order_weight;
  dst.max_item_weight = src.max_item_weight;
  dst.total_distance = src.total_distance;
  dst.estimated_battery = src.estimated_battery;
  dst.required_battery_with_buffer = src.required_battery_with_buffer;
  dst.trip_count = src.trip_count;

  list_node<planned_rack_allocation>* a = src.allocations.head;
  while (a != nullptr) {
    dst.allocations.insert_back(a->data);
    a = a->next;
  }

  list_node<picking_trip>* t = src.trips.head;
  while (t != nullptr) {
    picking_trip trip_copy;
    trip_copy.trip_number = t->data.trip_number;
    trip_copy.trip_distance = t->data.trip_distance;
    trip_copy.trip_battery = t->data.trip_battery;
    trip_copy.carried_weight = t->data.carried_weight;
    trip_copy.end_packing_station = t->data.end_packing_station;

    list_node<pick_action>* pk = t->data.picks.head;
    while (pk != nullptr) {
      trip_copy.picks.insert_back(pk->data);
      pk = pk->next;
    }

    list_node<route>* lg = t->data.legs.head;
    while (lg != nullptr) {
      route leg_copy;
      leg_copy.initial_loc = lg->data.initial_loc;
      leg_copy.dest_loc = lg->data.dest_loc;
      leg_copy.distance = lg->data.distance;
      leg_copy.battery_cost = lg->data.battery_cost;
      leg_copy.carried_weight = lg->data.carried_weight;
      copy_route(lg->data.path, leg_copy.path);
      trip_copy.legs.insert_back(leg_copy);
      lg = lg->next;
    }

    dst.trips.insert_back(trip_copy);
    t = t->next;
  }
}

int get_planned_qty_for_rack(const linkedList<rack_candidate_state>& rack_pool,
                             const string& product_id,
                             const string& rack_id) {
  int total = 0;
  list_node<rack_candidate_state>* curr = rack_pool.head;
  while (curr != nullptr) {
    if (curr->data.product_id == product_id && curr->data.rack_id == rack_id) {
      total += curr->data.remaining_planned_qty;
    }
    curr = curr->next;
  }
  return total;
}

}  // namespace

void picking_plan::clear() {
  allocations.clear();
  list_node<picking_trip>* t = trips.head;
  while (t != nullptr) {
    t->data.picks.clear();
    list_node<route>* lg = t->data.legs.head;
    while (lg != nullptr) {
      lg->data.path.clear();
      lg = lg->next;
    }
    t->data.legs.clear();
    t = t->next;
  }
  trips.clear();
  feasible = false;
  failure_reason = "";
  suggest_charging = false;
  total_distance = 0;
  estimated_battery = 0.0;
  required_battery_with_buffer = 0.0;
  trip_count = 0;
}

bool picking_planner::check_order_stock_availability(const customer_order* ord,
                                                     inventory& inv,
                                                     string& reason_out) const {
  reason_out = "";
  if (ord == nullptr) {
    reason_out = "couldn't find this order";
    return false;
  }
  if (ord->items.is_empty()) {
    reason_out = "there are no items in this order";
    return false;
  }

  list_node<order_item>* item_node = ord->items.head;
  while (item_node != nullptr) {
    const order_item& item = item_node->data;
    int needed = item.required_qty - item.delivered_qty;
    if (needed > 0) {
      avl_node* prod = inv.search_product(item.product_id);
      if (prod == nullptr) {
        reason_out = "product " + item.product_id + " isn't in inventory";
        return false;
      }
      int avail = inv.get_available_stock(item.product_id);
      if (avail < needed) {
        reason_out = "not enough stock for " + item.product_id +
                     " (need " + to_string(needed) +
                     ", only " + to_string(avail) + " available)";
        return false;
      }
    }
    item_node = item_node->next;
  }

  return true;
}

picking_plan picking_planner::generate_best_plan(customer_order* ord,
                                                 inventory& inv,
                                                 warehouse& w,
                                                 fleet_manager& fm) const {
  picking_plan best_plan;
  if (ord == nullptr) {
    best_plan.failure_reason = "order isn't available";
    return best_plan;
  }
  best_plan.order_id = ord->order_id;

  string stock_reason;
  if (!check_order_stock_availability(ord, inv, stock_reason)) {
    best_plan.failure_reason = stock_reason;
    return best_plan;
  }

  int total_weight = 0;
  int max_unit_weight = 0;

  list_node<order_item>* item_node = ord->items.head;
  while (item_node != nullptr) {
    int needed = item_node->data.required_qty - item_node->data.delivered_qty;
    if (needed > 0) {
      avl_node* prod = inv.search_product(item_node->data.product_id);
      total_weight += needed * prod->unit_weight;
      if (prod->unit_weight > max_unit_weight) {
        max_unit_weight = prod->unit_weight;
      }
    }
    item_node = item_node->next;
  }
  best_plan.total_order_weight = total_weight;
  best_plan.max_item_weight = max_unit_weight;

  linkedList<packing_station_info> packing_stations;
  collect_packing_stations(w, packing_stations);
  if (packing_stations.is_empty()) {
    best_plan.failure_reason = "no packing stations set up in the warehouse";
    return best_plan;
  }
  packing_stations.clear();

  bool any_available = false;
  bool any_eligible = false;
  bool any_capacity_ok = false;
  bool any_battery_short = false;

  list_node<robot*>* r_node = fm.robots.head;
  while (r_node != nullptr) {
    robot* r = r_node->data;
    r_node = r_node->next;

    if (r == nullptr || r->status != "Available") {
      continue;
    }
    any_available = true;

    if (!r->is_eligible_for_order(total_weight, max_unit_weight)) {
      continue;
    }
    any_eligible = true;

    if (r->max_capacity < max_unit_weight) {
      continue;
    }
    any_capacity_ok = true;

    linkedList<rack_candidate_state> rack_pool;
    bool all_items_allocated = true;

    list_node<order_item>* it = ord->items.head;
    while (it != nullptr && all_items_allocated) {
      int needed = it->data.required_qty - it->data.delivered_qty;
      if (needed > 0) {
        avl_node* prod = inv.search_product(it->data.product_id);
        if (prod == nullptr) {
          all_items_allocated = false;
          break;
        }

        int remaining = needed;
        while (remaining > 0) {
          rack_entry* best_rack = nullptr;
          int best_dist = INT_MAX;

          list_node<rack_entry*>* rk_node = prod->racks.head;
          while (rk_node != nullptr) {
            rack_entry* rk = rk_node->data;
            int already_planned = get_planned_qty_for_rack(rack_pool, prod->product_id, rk->rack_id);
            int effective_avail = rk->get_available_quantity() - already_planned;
            if (effective_avail > 0) {
              location* rloc = w.searchLocation(rk->location_id);
              if (rloc != nullptr && rloc->type == "RACK") {
                linkedList<string> tmp_path;
                int dist = w.findShortestRoute(r->current_location, rk->location_id, tmp_path);
                tmp_path.clear();
                if (dist != -1) {
                  if (best_rack == nullptr ||
                      dist < best_dist ||
                      (dist == best_dist && rk->rack_id < best_rack->rack_id)) {
                    best_rack = rk;
                    best_dist = dist;
                  }
                }
              }
            }
            rk_node = rk_node->next;
          }

          if (best_rack == nullptr) {
            all_items_allocated = false;
            break;
          }

          int already_planned = get_planned_qty_for_rack(rack_pool, prod->product_id, best_rack->rack_id);
          int effective_avail = best_rack->get_available_quantity() - already_planned;
          int take = (effective_avail < remaining) ? effective_avail : remaining;

          bool merged = false;
          list_node<rack_candidate_state>* st_curr = rack_pool.head;
          while (st_curr != nullptr) {
            if (st_curr->data.product_id == prod->product_id &&
                st_curr->data.rack_id == best_rack->rack_id) {
              st_curr->data.remaining_planned_qty += take;
              merged = true;
              break;
            }
            st_curr = st_curr->next;
          }
          if (!merged) {
            rack_candidate_state state;
            state.product_id = prod->product_id;
            state.rack_id = best_rack->rack_id;
            state.location_id = best_rack->location_id;
            state.remaining_planned_qty = take;
            state.unit_weight = prod->unit_weight;
            rack_pool.insert_back(state);
          }

          remaining -= take;
        }
      }
      it = it->next;
    }

    if (!all_items_allocated) {
      rack_pool.clear();
      continue;
    }

    picking_plan cand;
    cand.order_id = ord->order_id;
    cand.robot_id = r->id;
    cand.total_order_weight = total_weight;
    cand.max_item_weight = max_unit_weight;

    list_node<rack_candidate_state>* pool_it = rack_pool.head;
    while (pool_it != nullptr) {
      planned_rack_allocation alloc;
      alloc.product_id = pool_it->data.product_id;
      alloc.rack_id = pool_it->data.rack_id;
      alloc.location_id = pool_it->data.location_id;
      alloc.quantity = pool_it->data.remaining_planned_qty;
      alloc.unit_weight = pool_it->data.unit_weight;
      cand.allocations.insert_back(alloc);
      pool_it = pool_it->next;
    }

    string current_loc = r->current_location;
    int trip_num = 1;
    bool route_ok = true;

    while (true) {
      int total_rem_units = 0;
      list_node<rack_candidate_state>* rem_check = rack_pool.head;
      while (rem_check != nullptr) {
        total_rem_units += rem_check->data.remaining_planned_qty;
        rem_check = rem_check->next;
      }
      if (total_rem_units == 0) {
        break;
      }

      picking_trip current_trip;
      current_trip.trip_number = trip_num++;
      int current_trip_weight = 0;

      while (true) {
        rack_candidate_state* nearest_state = nullptr;
        int nearest_dist = INT_MAX;
        linkedList<string> nearest_path;

        list_node<rack_candidate_state>* s_node = rack_pool.head;
        while (s_node != nullptr) {
          if (s_node->data.remaining_planned_qty > 0) {
            linkedList<string> p;
            int d = w.findShortestRoute(current_loc, s_node->data.location_id, p);
            if (d != -1) {
              if (nearest_state == nullptr ||
                  d < nearest_dist ||
                  (d == nearest_dist && s_node->data.rack_id < nearest_state->rack_id)) {
                nearest_state = &s_node->data;
                nearest_dist = d;
                copy_route(p, nearest_path);
              }
            }
            p.clear();
          }
          s_node = s_node->next;
        }

        if (nearest_state == nullptr) {
          route_ok = false;
          break;
        }

        int remaining_cap = r->max_capacity - current_trip_weight;
        int max_units_by_cap = (nearest_state->unit_weight > 0)
                                   ? (remaining_cap / nearest_state->unit_weight)
                                   : 0;

        if (max_units_by_cap <= 0) {
          nearest_path.clear();
          break;
        }

        int take_units = (nearest_state->remaining_planned_qty < max_units_by_cap)
                             ? nearest_state->remaining_planned_qty
                             : max_units_by_cap;

        route leg;
        leg.initial_loc = current_loc;
        leg.dest_loc = nearest_state->location_id;
        leg.distance = nearest_dist;
        leg.battery_cost = nearest_dist * r->get_battery_rate();
        leg.carried_weight = current_trip_weight;
        copy_route(nearest_path, leg.path);
        nearest_path.clear();

        current_trip.legs.insert_back(leg);
        current_trip.trip_distance += leg.distance;
        current_trip.trip_battery += leg.battery_cost;

        pick_action act(nearest_state->product_id,
                        nearest_state->rack_id,
                        nearest_state->location_id,
                        take_units,
                        nearest_state->unit_weight);
        current_trip.picks.insert_back(act);

        current_trip_weight += take_units * nearest_state->unit_weight;
        nearest_state->remaining_planned_qty -= take_units;
        current_loc = nearest_state->location_id;

        int next_cap_left = r->max_capacity - current_trip_weight;
        bool can_fit_any_more = false;
        list_node<rack_candidate_state>* more_it = rack_pool.head;
        while (more_it != nullptr) {
          if (more_it->data.remaining_planned_qty > 0 &&
              more_it->data.unit_weight <= next_cap_left) {
            can_fit_any_more = true;
            break;
          }
          more_it = more_it->next;
        }
        if (!can_fit_any_more) {
          break;
        }
      }

      if (!route_ok) {
        break;
      }

      int pack_dist = INT_MAX;
      linkedList<string> pack_path;
      string station_id = find_nearest_packing_station(current_loc, w, pack_dist, pack_path);
      if (station_id.empty() || pack_dist == INT_MAX) {
        route_ok = false;
        break;
      }

      route drop_leg;
      drop_leg.initial_loc = current_loc;
      drop_leg.dest_loc = station_id;
      drop_leg.distance = pack_dist;
      drop_leg.battery_cost = pack_dist * r->get_battery_rate();
      drop_leg.carried_weight = current_trip_weight;
      copy_route(pack_path, drop_leg.path);
      pack_path.clear();

      current_trip.legs.insert_back(drop_leg);
      current_trip.trip_distance += drop_leg.distance;
      current_trip.trip_battery += drop_leg.battery_cost;
      current_trip.carried_weight = current_trip_weight;
      current_trip.end_packing_station = station_id;

      cand.total_distance += current_trip.trip_distance;
      cand.estimated_battery += current_trip.trip_battery;
      cand.trip_count++;
      cand.trips.insert_back(current_trip);

      current_loc = station_id;
    }

    rack_pool.clear();

    if (!route_ok || cand.trip_count == 0) {
      cand.clear();
      continue;
    }

    cand.required_battery_with_buffer = cand.estimated_battery * 1.10;
    if (r->battery < cand.required_battery_with_buffer) {
      any_battery_short = true;
      cand.clear();
      continue;
    }

    cand.feasible = true;
    if (is_better_plan(cand, best_plan)) {
      copy_plan(cand, best_plan);
    }
    cand.clear();
  }

  if (!best_plan.feasible) {
    if (!any_available) {
      best_plan.failure_reason = "no robots are free right now";
    } else if (!any_eligible) {
      best_plan.failure_reason = "no free robot is eligible for this order";
    } else if (!any_capacity_ok) {
      best_plan.failure_reason = "no eligible robot can lift the heaviest item (" +
                                 to_string(max_unit_weight) + " kg)";
    } else if (any_battery_short) {
      best_plan.failure_reason = "battery is too low (needs a 10% safety margin)";
      best_plan.suggest_charging = true;
    } else {
      best_plan.failure_reason = "couldn't find a valid path to the racks or packing station";
    }
  }

  return best_plan;
}

void picking_planner::display_plan(const picking_plan& plan) const {
  cout << endl << "=== Picking Plan for Order " << plan.order_id << " ===" << endl;
  if (!plan.feasible) {
    cout << "Could not build a plan: " << plan.failure_reason << endl;
    if (plan.suggest_charging) {
      cout << "Tip: Send an eligible robot to charge and try again." << endl;
    }
    return;
  }

  cout << "Assigned Robot: " << plan.robot_id << endl;
  cout << "Total Order Weight: " << plan.total_order_weight << " kg"
       << " | Trips Needed: " << plan.trip_count << endl;
  cout << "Total Travel Distance: " << plan.total_distance << endl;
  cout << fixed << setprecision(2)
       << "Estimated Battery Use: " << plan.estimated_battery << "%"
       << " (required with 10% buffer: " << plan.required_battery_with_buffer << "%)" << endl;

  cout << endl << "Rack Allocations:" << endl;
  list_node<planned_rack_allocation>* al = plan.allocations.head;
  while (al != nullptr) {
    cout << "  - Product " << al->data.product_id
         << " | Rack " << al->data.rack_id
         << " (" << al->data.location_id << ")"
         << " | Qty: " << al->data.quantity << endl;
    al = al->next;
  }

  list_node<picking_trip>* tr = plan.trips.head;
  while (tr != nullptr) {
    cout << endl << "Trip " << tr->data.trip_number
         << " | Carried Weight: " << tr->data.carried_weight << " kg"
         << " | Distance: " << tr->data.trip_distance
         << " | Battery: " << fixed << setprecision(2) << tr->data.trip_battery << "%" << endl;

    cout << "  Items to Pick:" << endl;
    list_node<pick_action>* pk = tr->data.picks.head;
    while (pk != nullptr) {
      cout << "    * " << pk->data.product_id << " x " << pk->data.quantity
           << " from Rack " << pk->data.rack_id << " (" << pk->data.location_id << ")" << endl;
      pk = pk->next;
    }

    cout << "  Route:" << endl;
    list_node<route>* lg = tr->data.legs.head;
    while (lg != nullptr) {
      cout << "    * " << lg->data.initial_loc << " -> " << lg->data.dest_loc
           << " (dist: " << lg->data.distance
           << ", battery: " << fixed << setprecision(2) << lg->data.battery_cost << "%): ";
      list_node<string>* p = lg->data.path.head;
      while (p != nullptr) {
        cout << p->data;
        if (p->next != nullptr) {
          cout << " -> ";
        }
        p = p->next;
      }
      cout << endl;
      lg = lg->next;
    }
    tr = tr->next;
  }
}

bool picking_planner::confirm_and_execute_plan(const picking_plan& plan,
                                               order_manager& om,
                                               inventory& inv,
                                               warehouse& w,
                                               fleet_manager& fm) const {
  if (!plan.feasible) {
    cout << "This plan isn't feasible, so it can't be confirmed." << endl;
    return false;
  }

  customer_order* ord = om.search_order(plan.order_id);
  if (ord == nullptr) {
    cout << "Couldn't find order " << plan.order_id << "." << endl;
    return false;
  }

  robot* r = fm.searchRobot(plan.robot_id);
  if (r == nullptr || r->status != "Available") {
    cout << "Robot " << plan.robot_id << " isn't available anymore." << endl;
    return false;
  }

  string reason;
  if (!check_order_stock_availability(ord, inv, reason)) {
    cout << "Reservation cancelled (" << reason << "). Nothing was reserved." << endl;
    return false;
  }

  list_node<order_item>* item_node = ord->items.head;
  while (item_node != nullptr) {
    int needed = item_node->data.required_qty - item_node->data.delivered_qty;
    if (needed > 0) {
      if (!inv.reserve_stock(item_node->data.product_id,
                             ord->order_id,
                             needed,
                             r->current_location,
                             w)) {
        inv.release_reservations(ord->order_id);
        cout << "cant reserve " << item_node->data.product_id << ", rolled back partial reservations." << endl;
        return false;
      }
    }
    item_node = item_node->next;
  }

  om.mark_reserved(ord->order_id);
  if (!fm.assignRobot(r->id, ord->order_id)) {
    inv.release_reservations(ord->order_id);
    cout << "cant assign robot " << r->id << ", released reservations." << endl;
    return false;
  }
  om.mark_assigned(ord->order_id, r->id);
  return true;
}

customer_order* picking_planner::select_next_reservable_pending_order(
    order_manager& om,
    inventory& inv,
    string& last_failure_reason) const {
  last_failure_reason = "";
  if (om.pending_queue.is_empty()) {
    return nullptr;
  }

  pending_order_queue deferred;

  while (!om.pending_queue.is_empty()) {
    customer_order* candidate = om.pending_queue.dequeue();
    if (candidate == nullptr) {
      continue;
    }
    if (candidate->status != "Pending") {
      continue;
    }

    string reason;
    if (check_order_stock_availability(candidate, inv, reason)) {
      while (!deferred.is_empty()) {
        customer_order* skipped = deferred.dequeue();
        if (skipped != nullptr) {
          om.pending_queue.push_front(skipped);
        }
      }
      return candidate;
    }

    cout << "Skipping order " << candidate->order_id << ": " << reason << endl;
    last_failure_reason = reason;
    deferred.enqueue(candidate);
  }

  while (!deferred.is_empty()) {
    customer_order* skipped = deferred.dequeue();
    if (skipped != nullptr) {
      om.pending_queue.push_front(skipped);
    }
  }
  return nullptr;
}