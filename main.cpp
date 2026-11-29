
#include <iostream>

#include "Inventory.h"
#include "Order.h"
#include "charging.h"
#include "file_handler.h"
#include "robot.h"
#include "warehouse.h"

using namespace std;

int main() {
  warehouse w;
  inventory inv;
  order_manager om;
  fleet_manager fleet;
  charging_manager chargers;

  cout << "=== 1. LOADING ALL DATA ===\n";
  w.LoadLocations();

  warehouse_data data;
  inv.load_inventory(data, w);
  om.load_orders(data, inv);
  clear_warehouse_data(data);

  fleet.loadRobots(w);
  chargers.loadChargers(w);

  cout << "\n=== 2. MODULE 1: ROUTE TEST ===\n";
  w.displayRoute("L01", "L08");

  cout << "\n=== 3. MODULE 2: INVENTORY & ALLOCATION TEST ===\n";
  inv.display_products();
  inv.display_reorder_alerts();

  cout << "\n-- Testing nearest rack allocation for P101 (qty 12 from L01) --\n";
  if (inv.allocate_nearest_rack("P101", "TEST_O1", 12, "L01", w)) {
    cout << "Allocated 12 units of P101! Available now: "
         << inv.get_available_stock("P101") << endl;
    inv.release_reservations("TEST_O1");
    cout << "Released TEST_O1! Available restored to: "
         << inv.get_available_stock("P101") << endl;
  }

  cout << "\n=== 4. MODULE 3: ORDER QUEUE & CANCEL TEST ===\n";
  om.display_pending_queue();
  cout << "Queue size: " << om.get_pending_queue_size() << endl;

  cout << "-- Cancelling O102 while Pending --\n";
  om.cancel_order("O102", &inv, &fleet);
  om.display_pending_queue();

  cout << "\n=== 5. MODULE 4 & 7: CHARGING TEST ===\n";
  fleet.updateBattery("RB01", 15.0);
  fleet.updateBattery("RB02", 15.0);
  fleet.updateBattery("RB03", 15.0);
  fleet.updateBattery("RB04", 0.5);  // too low to reach any station

  chargers.displayRobotsNeedingCharging(fleet);

  cout << "\n-- Sending RB01, RB02, RB03, RB04 to charge --\n";
  chargers.sendRobotToCharge("RB01", w, fleet);
  chargers.sendRobotToCharge("RB02", w, fleet);
  chargers.sendRobotToCharge("RB03", w, fleet);
  chargers.sendRobotToCharge("RB04", w, fleet);  // expect Unavailable

  chargers.displayAllStations();

  cout << "\n-- Completing charge for RB01 --\n";
  chargers.completeCharging("RB01", fleet);
  chargers.displayAllStations();

  cout << "\n-- Final Robot Statuses --\n";
  fleet.displayAllRobots();

  return 0;
}
