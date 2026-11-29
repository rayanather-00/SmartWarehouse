#pragma once
#include <string>

#include "Inventory.h"
#include "Stack.h"
#include "robot.h"
#include "warehouse.h"

using namespace std;

class undo_operation {
 public:
  string operation_type;  // "MANUAL_QTY_UPDATE", "BLOCK_PATHWAY", "ROBOT_MAINTENANCE"
  string product_id;
  string rack_id;
  int old_quantity;
  int new_quantity;
  string loc1;
  string loc2;
  string old_status;
  string robot_id;

  undo_operation() {
    old_quantity = 0;
    new_quantity = 0;
  }
};

class undo_manager {
 public:
  stack<undo_operation> history;

  void recordQtyUpdate(const string& product_id, const string& rack_id, int old_qty, int new_qty);
  void recordBlockPathway(const string& loc1, const string& loc2, const string& old_status = "OPEN");
  void recordMaintenance(const string& robot_id, const string& old_status);
  void displayLastOperation();
  bool undoLast(warehouse& w, inventory& inv, fleet_manager& fleet);
  bool discardTop();
};
