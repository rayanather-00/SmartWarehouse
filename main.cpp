#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#include "Execution.h"
#include "Inventory.h"
#include "Order.h"
#include "PickingPlan.h"
#include "charging.h"
#include "file_handler.h"
#include "robot.h"
#include "undoManager.h"
#include "warehouse.h"

using namespace std;
// removes extra spaces tabs and newline chars from both ends of input
static string trim_input(const string& s) {
  int start = 0;
  int end = (int)s.length() - 1;
  while (start <= end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
    start++;
  }
  while (end >= start && (s[end] == ' ' || s[end] == '\t' || s[end] == '\r' || s[end] == '\n')) {
    end--;
  }
  if (start > end) {
    return "";
  }
  return s.substr(start, end - start + 1);
}

static string readString(const string& prompt) {
  while (true) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
      return "";
    }
    line = trim_input(line);
    if (!line.empty()) {
      return line;
    }
    cout << "Input cannot be empty. Please try again.\n";
  }
}

static int readInt(const string& prompt, int min_val, int max_val) {
  while (true) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
      return min_val;
    }
    line = trim_input(line);
    stringstream ss(line);
    int val;
    char extra;
    if ((ss >> val) && !(ss >> extra) && val >= min_val && val <= max_val) {
      return val;
    }
    cout << "Invalid number. Enter an integer between " << min_val << " and " << max_val << ".\n";
  }
}

static double readDouble(const string& prompt, double min_val, double max_val) {
  while (true) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
      return min_val;
    }
    line = trim_input(line);
    stringstream ss(line);
    double val;
    char extra;
    if ((ss >> val) && !(ss >> extra) && val >= min_val && val <= max_val) {
      return val;
    }
    cout << "Invalid value. Enter a number between " << min_val << " and " << max_val << ".\n";
  }
}

static bool readYesNo(const string& prompt) {
  while (true) {
    string ans = readString(prompt);
    if (ans == "y" || ans == "Y" || ans == "yes" || ans == "YES") {
      return true;
    }
    if (ans == "n" || ans == "N" || ans == "no" || ans == "NO") {
      return false;
    }
    cout << "Please enter y or n.\n";
  }
}

// submenu for module 1 warehouse layout and pathways
static void menuWarehouse(warehouse& w, undo_manager& undo) {
  while (true) {
    cout << "\n MODULE 1: WAREHOUSE & PATHWAYS \n";
    cout << "1. Display all locations and pathways\n";
    cout << "2. Add new location\n";
    cout << "3. Add pathway\n";
    cout << "4. Remove pathway\n";
    cout << "5. Block pathway\n";
    cout << "6. Reopen blocked pathway\n";
    cout << "7. Search location by ID\n";
    cout << "8. Check connectivity (BFS)\n";
    cout << "9. Find shortest route (Dijkstra)\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 9);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      w.displayAll();
    }
    else if (choice == 2) {
      string id = readString("Location ID (e.g. L16): ");
      string type = readString("Type (RACK / PACKING / CHARGING): ");
      string name = readString("Location Name: ");
      w.addLocation(id, name, type);
    }
    else if (choice == 3) {
      string l1 = readString("Location 1 ID: ");
      string l2 = readString("Location 2 ID: ");
      int dist = readInt("Distance (> 0): ", 1, 100000);
      string status = readString("Status (OPEN / BLOCKED): ");
      w.addPathway(l1, l2, dist, status);
    }
    else if (choice == 4) {
      string l1 = readString("Location 1 ID: ");
      string l2 = readString("Location 2 ID: ");
      w.removePathway(l1, l2);
    }
    else if (choice == 5) {
      string l1 = readString("Location 1 ID: ");
      string l2 = readString("Location 2 ID: ");

      // Check if currently OPEN before blocking so undo only records real transitions
      bool was_open = false;
      location* u = w.searchLocation(l1);
      if (u != nullptr) {
        list_node<pathway>* edge = u->pathways.head;
        while (edge != nullptr) {
          if (edge->data.id == l2 && edge->data.status == "OPEN") {
            was_open = true;
            break;
          }
          edge = edge->next;
        }
      }

      w.blockPathway(l1, l2);
      if (was_open) {
        undo.recordBlockPathway(l1, l2, "OPEN");
        cout << "Pathway blocked (recorded in undo stack).\n";
      }
    }
    else if (choice == 6) {
      string l1 = readString("Location 1 ID: ");
      string l2 = readString("Location 2 ID: ");
      w.reopenPathway(l1, l2);
    }
    else if (choice == 7) {
      string id = readString("Location ID: ");
      location* loc = w.searchLocation(id);
      if (loc == nullptr) {
        cout << "Location not found.\n";
      }
      else {
        cout << loc->id << " (" << loc->type << ") - " << loc->name << endl;
      }
    }
    else if (choice == 8) {
      string l1 = readString("Start Location ID: ");
      string l2 = readString("End Location ID: ");
      cout << (w.checkIfConnectedBFS(l1, l2) ? "Locations ARE connected.\n" : "Locations are NOT connected.\n");
    }
    else if (choice == 9) {
      string l1 = readString("Start Location ID: ");
      string l2 = readString("End Location ID: ");
      w.displayRoute(l1, l2);
    }
  }
}

// submenu for module 2 product inventory and racks
static void menuInventory(inventory& inv, warehouse& w, undo_manager& undo) {
  while (true) {
    cout << "\n MODULE 2: INVENTORY & RACKS \n";
    cout << "1. Display all products and racks\n";
    cout << "2. Insert new product\n";
    cout << "3. Delete product\n";
    cout << "4. Search product by ID\n";
    cout << "5. Add rack entry to product\n";
    cout << "6. Update rack quantity (manual)\n";
    cout << "7. Remove empty rack entry\n";
    cout << "8. Check product stock summary\n";
    cout << "9. Display reorder alerts\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 9);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      inv.display_products();
    }
    else if (choice == 2) {
      string id = readString("Product ID (e.g. P111): ");
      string name = readString("Product Name: ");
      int wt = readInt("Unit Weight (kg, > 0): ", 1, 1000);
      int reorder = readInt("Reorder Level (>= 0): ", 0, 100000);
      inv.insert_product(id, name, wt, reorder);
    }
    else if (choice == 3) {
      string id = readString("Product ID to delete: ");
      inv.delete_product(id);
    }
    else if (choice == 4) {
      string id = readString("Product ID: ");
      avl_node* p = inv.search_product(id);
      if (p == nullptr) {
        cout << "Product not found.\n";
      }
      else {
        cout << "Product: " << p->product_id << " | " << p->name
             << " | Weight: " << p->unit_weight << " kg"
             << " | Reorder: " << p->reorder_level << endl;
        list_node<rack_entry*>* r = p->racks.head;
        while (r != nullptr) {
          cout << "  Rack " << r->data->rack_id << " (" << r->data->location_id << ")"
               << " | Total: " << r->data->total_quantity
               << " | Reserved: " << r->data->reserved_quantity
               << " | Available: " << r->data->get_available_quantity() << endl;
          r = r->next;
        }
      }
    }
    else if (choice == 5) {
      string pid = readString("Product ID: ");
      string rid = readString("Rack ID (e.g. RK01): ");
      string lid = readString("Rack Location ID (e.g. L01): ");
      int qty = readInt("Initial Quantity (>= 0): ", 0, 100000);
      if (inv.add_rack(pid, rid, lid, qty, w)) {
        cout << "Rack entry added.\n";
      }
    }
    else if (choice == 6) {
      string pid = readString("Product ID: ");
      string rid = readString("Rack ID: ");
      avl_node* prod = inv.search_product(pid);
      int old_qty = -1;
      if (prod != nullptr) {
        list_node<rack_entry*>* curr = prod->racks.head;
        while (curr != nullptr) {
          if (curr->data->rack_id == rid) {
            old_qty = curr->data->total_quantity;
            break;
          }
          curr = curr->next;
        }
      }
      int new_qty = readInt("New Total Quantity (>= 0): ", 0, 100000);
      if (inv.update_quantity(pid, rid, new_qty)) {
        if (old_qty != -1) {
          undo.recordQtyUpdate(pid, rid, old_qty, new_qty);
        }
        cout << "Quantity updated (recorded in undo stack).\n";
      }
      else {
        cout << "Quantity update failed.\n";
      }
    }
    else if (choice == 7) {
      string pid = readString("Product ID: ");
      string rid = readString("Rack ID: ");
      if (inv.remove_rack(pid, rid)) {
        cout << "Rack entry removed.\n";
      }
      else {
        cout << "Could not remove rack (must exist with 0 total and 0 reserved).\n";
      }
    }
    else if (choice == 8) {
      string pid = readString("Product ID: ");
      int total = inv.get_total_stock(pid);
      if (total == -1) {
        cout << "Product not found.\n";
      }
      else {
        cout << "Total Stock: " << total
             << " | Available Stock: " << inv.get_available_stock(pid) << endl;
      }
    }
    else if (choice == 9) {
      inv.display_reorder_alerts();
    }
  }
}

// submenu for module 3 customer orders and pending queue
static void menuOrders(order_manager& om, inventory& inv, fleet_manager& fleet) {
  while (true) {
    cout << "\n MODULE 3: CUSTOMER ORDERS \n";
    cout << "1. Add new customer order\n";
    cout << "2. Add product to a Pending order\n";
    cout << "3. Search order by ID\n";
    cout << "4. Display pending queue (front -> rear, size, peek)\n";
    cout << "5. Display pending orders\n";
    cout << "6. Display completed orders\n";
    cout << "7. Display all orders\n";
    cout << "8. Cancel order\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 8);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      string oid = readString("Order ID (e.g. O111): ");
      string cid = readString("Customer ID (e.g. CU11): ");
      if (om.add_order(oid, cid, "Pending", true)) {
        int n = readInt("How many products to add? ", 1, 50);
        for (int i = 0; i < n; i++) {
          cout << "Item " << (i + 1) << ":\n";
          string pid = readString("  Product ID: ");
          int qty = readInt("  Quantity (> 0): ", 1, 100000);
          om.add_item(oid, pid, qty, inv);
        }
        cout << "Order " << oid << " added to pending queue.\n";
      }
    }
    else if (choice == 2) {
      string oid = readString("Pending Order ID: ");
      string pid = readString("Product ID: ");
      int qty = readInt("Quantity (> 0): ", 1, 100000);
      if (om.add_item(oid, pid, qty, inv)) {
        cout << "Item added/merged.\n";
      }
    }
    else if (choice == 3) {
      string oid = readString("Order ID: ");
      customer_order* ord = om.search_order(oid);
      if (ord == nullptr) {
        cout << "Order not found.\n";
      }
      else {
        cout << "Order: " << ord->order_id << " | Customer: " << ord->customer_id
             << " | Status: " << ord->status;
        if (!ord->assigned_robot_id.empty()) {
          cout << " | Robot: " << ord->assigned_robot_id;
        }
        cout << "\nItems:\n";
        list_node<order_item>* curr = ord->items.head;
        while (curr != nullptr) {
          cout << "  " << curr->data.product_id
               << " | Required: " << curr->data.required_qty
               << " | Delivered: " << curr->data.delivered_qty << endl;
          curr = curr->next;
        }
      }
    }
    else if (choice == 4) {
      om.display_pending_queue();
      cout << "Queue size: " << om.get_pending_queue_size() << endl;
      customer_order* front = om.peek_pending_order();
      if (front != nullptr) {
        cout << "Front order (peek): " << front->order_id << endl;
      }
    }
    else if (choice == 5) {
      om.display_pending_orders();
    }
    else if (choice == 6) {
      om.display_completed_orders();
    }
    else if (choice == 7) {
      om.display_all_orders();
    }
    else if (choice == 8) {
      string oid = readString("Order ID to cancel: ");
      if (om.cancel_order(oid, &inv, &fleet)) {
        cout << "Order " << oid << " cancelled.\n";
      }
    }
  }
}

// submenu for module 4 robot fleet management
static void menuFleet(fleet_manager& fleet, warehouse& w, undo_manager& undo) {
  while (true) {
    cout << "\n MODULE 4: ROBOT FLEET \n";
    cout << "1. Display all robots\n";
    cout << "2. Display available robots\n";
    cout << "3. Register new robot\n";
    cout << "4. Search robot by ID\n";
    cout << "5. Update robot battery level\n";
    cout << "6. Mark robot Unavailable (maintenance)\n";
    cout << "7. Return robot from maintenance (Available)\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 7);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      fleet.displayAllRobots();
    }
    else if (choice == 2) {
      fleet.displayAvailableRobots();
    }
    else if (choice == 3) {
      string id = readString("Robot ID (e.g. RB06): ");
      string type = readString("Type (Picker / Carrier / Heavy-duty): ");
      string loc = readString("Starting Location ID: ");
      double bat = readDouble("Battery % (0 to 100): ", 0.0, 100.0);
      int cap = readInt("Max Capacity (kg): ", 1, 60);
      if (fleet.registerRobot(id, type, loc, bat, cap, "Available", "", w)) {
        cout << "Robot " << id << " registered.\n";
      }
    }
    else if (choice == 4) {
      string id = readString("Robot ID: ");
      robot* r = fleet.searchRobot(id);
      if (r == nullptr) {
        cout << "Robot not found.\n";
      }
      else {
        cout << r->id << " | Type: " << r->type
             << " | Loc: " << r->current_location
             << " | Battery: " << fixed << setprecision(1) << r->battery << "%"
             << " | Cap: " << r->max_capacity << " kg"
             << " | Status: " << r->status
             << " | Task: " << (r->assigned_task.empty() ? "NONE" : r->assigned_task) << endl;
      }
    }
    else if (choice == 5) {
      string id = readString("Robot ID: ");
      double bat = readDouble("New Battery % (0 to 100): ", 0.0, 100.0);
      if (fleet.updateBattery(id, bat)) {
        cout << "Battery updated.\n";
      }
    }
    else if (choice == 6) {
      string id = readString("Robot ID: ");
      robot* r = fleet.searchRobot(id);
      string old_status = (r != nullptr) ? r->status : "";
      if (fleet.setMaintenance(id, true)) {
        undo.recordMaintenance(id, old_status);
        cout << "Robot " << id << " set to Unavailable (recorded in undo stack).\n";
      }
    }
    else if (choice == 7) {
      string id = readString("Robot ID: ");
      robot* r = fleet.searchRobot(id);
      string old_status = (r != nullptr) ? r->status : "";
      if (fleet.setMaintenance(id, false)) {
        undo.recordMaintenance(id, old_status);
        cout << "Robot " << id << " returned to Available (recorded in undo stack).\n";
      }
    }
  }
}

// Submenu 5 & 6: Picking Plan Generation & Execution
static void menuPickingAndExecution(order_manager& om, warehouse& w, inventory& inv,
                                    fleet_manager& fleet, execution_manager& exec) {
  while (true) {
    cout << "\n MODULES 5 & 6: PICKING PLANS & EXECUTION \n";
    cout << "1. Auto-select oldest eligible pending order & generate plan\n";
    cout << "2. Generate plan for a specific Pending order (supports partial shortage)\n";
    cout << "3. Execute / manage an active assigned picking plan\n";
    cout << "4. View all active assigned plans\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 4);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      picking_plan* plan = nullptr;
      customer_order* ord =
          picking_planner::selectNextEligiblePendingOrder(om, w, inv, fleet, plan);
      if (ord != nullptr && plan != nullptr) {
        picking_planner::displayPlan(plan);
        if (readYesNo("Confirm and assign this picking plan? (y/n): ")) {
          if (picking_planner::confirmAndAssignPlan(plan, om, inv, fleet, w)) {
            exec.addPlan(plan);
            exec.runExecutionConsole(plan->order_id, w, inv, fleet, om);
            cin.ignore(10000, '\n');  // clear trailing newline after Execution console
          }
          else {
            picking_planner::destroyPlan(plan);
          }
        }
        else {
          picking_planner::destroyPlan(plan);
          cout << "Plan discarded. No inventory reserved.\n";
        }
      }
    }
    else if (choice == 2) {
      string oid = readString("Enter Pending Order ID: ");
      customer_order* ord = om.search_order(oid);
      if (ord == nullptr) {
        cout << "Order not found.\n";
        continue;
      }

      picking_plan* plan = nullptr;
      bool ok = picking_planner::generatePlanForOrder(ord, w, inv, fleet, false, plan);

      if (!ok && ord->status == "Pending") {
        bool dummy_partial = false;
        if (!picking_planner::checkOrderStock(ord, inv, false, dummy_partial, false)) {
          if (readYesNo("Stock shortage detected. Reserve available quantity only? (y/n): ")) {
            ok = picking_planner::generatePlanForOrder(ord, w, inv, fleet, true, plan);
          }
        }
      }

      if (ok && plan != nullptr) {
        picking_planner::displayPlan(plan);
        if (readYesNo("Confirm and assign this picking plan? (y/n): ")) {
          if (picking_planner::confirmAndAssignPlan(plan, om, inv, fleet, w)) {
            exec.addPlan(plan);
            exec.runExecutionConsole(plan->order_id, w, inv, fleet, om);
            cin.ignore(10000, '\n');
          }
          else {
            picking_planner::destroyPlan(plan);
          }
        }
        else {
          picking_planner::destroyPlan(plan);
          cout << "Plan discarded. No inventory reserved.\n";
        }
      }
    }
    else if (choice == 3) {
      exec.displayActivePlans();
      if (!exec.active_plans.is_empty()) {
        string oid = readString("Enter Order ID to execute/manage: ");
        if (exec.searchPlanByOrder(oid) == nullptr) {
          cout << "No active plan for order " << oid << ".\n";
        }
        else {
          exec.runExecutionConsole(oid, w, inv, fleet, om);
          cin.ignore(10000, '\n');
        }
      }
    }
    else if (choice == 4) {
      exec.displayActivePlans();
    }
  }
}

// submenu for module 7 battery levels and charging stations
static void menuCharging(charging_manager& chargers, warehouse& w, fleet_manager& fleet) {
  while (true) {
    cout << "\n MODULE 7: BATTERY & CHARGING \n";
    cout << "1. Display all charging stations\n";
    cout << "2. Identify robots needing charging (< 20%)\n";
    cout << "3. Send robot to charge\n";
    cout << "4. Complete charging for a robot\n";
    cout << "5. Remove robot from charging waiting queue\n";
    cout << "6. Update robot battery level\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 6);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      chargers.displayAllStations();
    }
    else if (choice == 2) {
      chargers.displayRobotsNeedingCharging(fleet);
    }
    else if (choice == 3) {
      string rid = readString("Robot ID to send for charging: ");
      chargers.sendRobotToCharge(rid, w, fleet);
    }
    else if (choice == 4) {
      string rid = readString("Robot ID that finished charging: ");
      chargers.completeCharging(rid, fleet);
    }
    else if (choice == 5) {
      string rid = readString("Robot ID to remove from queue: ");
      chargers.removeFromQueue(rid, fleet);
    }
    else if (choice == 6) {
      string rid = readString("Robot ID: ");
      double bat = readDouble("New Battery % (0 to 100): ", 0.0, 100.0);
      if (chargers.updateRobotBattery(rid, bat, fleet)) {
        cout << "Battery updated.\n";
      }
    }
  }
}

// submenu for module 8 undo stack and operation history
static void menuUndo(undo_manager& undo, warehouse& w, inventory& inv, fleet_manager& fleet) {
  while (true) {
    cout << "\nMODULE 8 OPERATION HISTORY & UNDO\n";
    cout << "1. Display most recent reversible operation\n";
    cout << "2. Undo most recent operation\n";
    cout << "3. Discard top undo entry\n";
    cout << "0. Back to Main Menu\n";

    int choice = readInt("Enter choice: ", 0, 3);
    if (choice == 0) {
      return;
    }
    else if (choice == 1) {
      undo.displayLastOperation();
    }
    else if (choice == 2) {
      undo.undoLast(w, inv, fleet);
    }
    else if (choice == 3) {
      undo.discardTop();
    }
  }
}

int main() {
  warehouse w;
  inventory inv;
  order_manager om;
  fleet_manager fleet;
  charging_manager chargers;
  execution_manager exec;
  undo_manager undo;

  cout << "Loading Smart Warehouse data...\n";
  w.LoadLocations();

  warehouse_data data;
  inv.load_inventory(data, w);
  om.load_orders(data, inv);
  clear_warehouse_data(data);

  fleet.loadRobots(w);
  chargers.loadChargers(w);

  while (true) {
    cout << "\n========================================\n";
    cout << "       SMART WAREHOUSE SYSTEM MENU\n";
    cout << "========================================\n";
    cout << "1. Warehouse Layout & Pathways (Module 1)\n";
    cout << "2. Inventory & Racks           (Module 2)\n";
    cout << "3. Customer Orders             (Module 3)\n";
    cout << "4. Robot Fleet                 (Module 4)\n";
    cout << "5. Picking Plans & Execution   (Modules 5 & 6)\n";
    cout << "6. Battery & Charging          (Module 7)\n";
    cout << "7. Operation History & Undo    (Module 8)\n";
    cout << "0. Exit\n";

    int choice = readInt("Select module: ", 0, 7);
    if (choice == 0) {
      cout << "Exiting Smart Warehouse System. Goodbye!\n";
      break;
    }
    else if (choice == 1) {
      menuWarehouse(w, undo);
    }
    else if (choice == 2) {
      menuInventory(inv, w, undo);
    }
    else if (choice == 3) {
      menuOrders(om, inv, fleet);
    }
    else if (choice == 4) {
      menuFleet(fleet, w, undo);
    }
    else if (choice == 5) {
      menuPickingAndExecution(om, w, inv, fleet, exec);
    }
    else if (choice == 6) {
      menuCharging(chargers, w, fleet);
    }
    else if (choice == 7) {
      menuUndo(undo, w, inv, fleet);
    }
  }

  return 0;
}
