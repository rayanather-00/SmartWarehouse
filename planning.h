#pragma once

#include <iostream>
#include <string>

#include "linkedList.h"
#include "Order.h"
#include "Inventory.h"
#include "robot.h"
#include "warehouse.h"

using namespace std;

struct route {
  string initial_loc;
  string dest_loc;
  int distance;
  double battery_cost;
  int carried_weight;
  linkedList<string> path;

  route(): initial_loc(""), dest_loc(""), distance(0), battery_cost(0.0), carried_weight(0) {}
};

struct pick_action {
  string product_id;
  string rack_id;
  string location_id;
  int quantity;
  int unit_weight;

  pick_action()
      : product_id(""),
        rack_id(""),
        location_id(""),
        quantity(0),
        unit_weight(0) {}

  pick_action(const string& p, const string& r, const string& l, int q, int w) : product_id(p), rack_id(r), location_id(l), quantity(q), unit_weight(w) {}
};

struct picking_trip {
  int trip_number;
  linkedList<pick_action> picks;
  linkedList<route> legs;
  int trip_distance;
  double trip_battery;
  int carried_weight;
  string end_packing_station;

  picking_trip() : trip_number(0), trip_distance(0), trip_battery(0.0), carried_weight(0), end_packing_station("") {}
};

struct planned_rack_allocation {
  string product_id;
  string rack_id;
  string location_id;
  int quantity;
  int unit_weight;

  planned_rack_allocation() : product_id(""), rack_id(""), location_id(""), quantity(0), unit_weight(0) {}
};

struct picking_plan {
  bool feasible;
  string failure_reason;
  bool suggest_charging;

  string order_id;
  string robot_id;
  int total_order_weight;
  int max_item_weight;
  int total_distance;
  double estimated_battery;
  double required_battery_with_buffer;
  int trip_count;

  linkedList<planned_rack_allocation> allocations;
  linkedList<picking_trip> trips;

  picking_plan(): 
        feasible(false),
        failure_reason(""),
        suggest_charging(false),
        order_id(""),
        robot_id(""),
        total_order_weight(0),
        max_item_weight(0),
        total_distance(0),
        estimated_battery(0.0),
        required_battery_with_buffer(0.0),
        trip_count(0) {}

  void clear();
};

class picking_planner {
 public:
  bool check_order_stock_availability(const customer_order* ord, inventory& inv, string& reason_out) const;

  picking_plan generate_best_plan(customer_order* ord, inventory& inv, warehouse& w, fleet_manager& fm) const;

  void display_plan(const picking_plan& plan) const;

  bool confirm_and_execute_plan(const picking_plan& plan,order_manager& om,inventory& inv,warehouse& w,fleet_manager& fm) const;

  customer_order* select_next_reservable_pending_order(order_manager& om,inventory& inv, string& last_failure_reason) const;
};