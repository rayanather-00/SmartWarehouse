#include "file_handler.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace std;

// helper function doubles the capacity of a dynamic array when it runs out of space.
template <typename T>
static void expand_array(T*& arr, int count, int& capacity) {
  int new_capacity = (capacity == 0) ? 10 : capacity * 2;
  T* temp = new T[new_capacity];

  for (int i = 0; i < count; i++) {
    temp[i] = arr[i];
  }

  delete[] arr;
  arr = temp;
  capacity = new_capacity;
}

// txt files usually sometimes have \r at end. it to tell line is ending here.
static void strip_carriage_return(string& line) {
  if (!line.empty() && line.back() == '\r') {
    line.pop_back();
  }
}


// format LocationID,Type,Name
bool load_locations(warehouse_data& data) {
  ifstream file("locations.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.locations;
  data.locations = nullptr;
  data.location_count = 0;
  data.location_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string id, type, name;
    getline(ss, id, ',');
    getline(ss, type, ',');
    getline(ss, name);

    if (id.empty()) {
      continue;
    }

    if (data.location_count >= data.location_capacity) {
      expand_array(data.locations, data.location_count, data.location_capacity);
    }

    data.locations[data.location_count].location_id = id;
    data.locations[data.location_count].type = type;
    data.locations[data.location_count].name = name;
    data.location_count++;
  }

  file.close();
  return true;
}

// format Location1,Location2,Distance,Status
bool load_pathways(warehouse_data& data) {
  ifstream file("pathways.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.pathways;
  data.pathways = nullptr;
  data.pathway_count = 0;
  data.pathway_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string loc1, loc2, distance, status;
    getline(ss, loc1, ',');
    getline(ss, loc2, ',');
    getline(ss, distance, ',');
    getline(ss, status);

    if (loc1.empty() || loc2.empty()) {
      continue;
    }

    if (data.pathway_count >= data.pathway_capacity) {
      expand_array(data.pathways, data.pathway_count, data.pathway_capacity);
    }

    data.pathways[data.pathway_count].location1 = loc1;
    data.pathways[data.pathway_count].location2 = loc2;
    data.pathways[data.pathway_count].distance = atoi(distance.c_str());
    data.pathways[data.pathway_count].status = status;
    data.pathway_count++;
  }

  file.close();
  return true;
}

// format ProductID,Name,UnitWeight,ReorderLevel
bool load_products(warehouse_data& data) {
  ifstream file("products.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.products;
  data.products = nullptr;
  data.product_count = 0;
  data.product_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string id, name, weight, reorder;
    getline(ss, id, ',');
    getline(ss, name, ',');
    getline(ss, weight, ',');
    getline(ss, reorder);

    if (id.empty()) {
      continue;
    }

    if (data.product_count >= data.product_capacity) {
      expand_array(data.products, data.product_count, data.product_capacity);
    }

    data.products[data.product_count].product_id = id;
    data.products[data.product_count].name = name;
    data.products[data.product_count].unit_weight = atoi(weight.c_str());
    data.products[data.product_count].reorder_level = atoi(reorder.c_str());
    data.product_count++;
  }

  file.close();
  return true;
}

// format RackID,LocationID,ProductID,TotalQuantity,ReservedQuantity
bool load_racks(warehouse_data& data) {
  ifstream file("racks.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.racks;
  data.racks = nullptr;
  data.rack_count = 0;
  data.rack_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string rack, location, product, total, reserved;
    getline(ss, rack, ',');
    getline(ss, location, ',');
    getline(ss, product, ',');
    getline(ss, total, ',');
    getline(ss, reserved);

    if (rack.empty()) {
      continue;
    }

    if (data.rack_count >= data.rack_capacity) {
      expand_array(data.racks, data.rack_count, data.rack_capacity);
    }

    data.racks[data.rack_count].rack_id = rack;
    data.racks[data.rack_count].location_id = location;
    data.racks[data.rack_count].product_id = product;
    data.racks[data.rack_count].total_quantity = atoi(total.c_str());
    data.racks[data.rack_count].reserved_quantity = atoi(reserved.c_str());
    data.rack_count++;
  }

  file.close();
  return true;
}

// format ChargingStationID,LocationID,TotalSlots
bool load_chargers(warehouse_data& data) {
  ifstream file("chargers.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.chargers;
  data.chargers = nullptr;
  data.charger_count = 0;
  data.charger_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string id, location, slots;
    getline(ss, id, ',');
    getline(ss, location, ',');
    getline(ss, slots);

    if (id.empty()) {
      continue;
    }

    if (data.charger_count >= data.charger_capacity) {
      expand_array(data.chargers, data.charger_count, data.charger_capacity);
    }

    data.chargers[data.charger_count].charging_station_id = id;
    data.chargers[data.charger_count].location_id = location;
    data.chargers[data.charger_count].total_slots = atoi(slots.c_str());
    data.charger_count++;
  }

  file.close();
  return true;
}

// format RobotID,Type,CurrentLocation,Battery,MaxCapacity,Status,AssignedTask
bool load_robots(warehouse_data& data) {
  ifstream file("robots.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.robots;
  data.robots = nullptr;
  data.robot_count = 0;
  data.robot_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string id, type, location, battery, capacity, status, task;
    getline(ss, id, ',');
    getline(ss, type, ',');
    getline(ss, location, ',');
    getline(ss, battery, ',');
    getline(ss, capacity, ',');
    getline(ss, status, ',');
    getline(ss, task);

    if (id.empty()) {
      continue;
    }

    if (data.robot_count >= data.robot_capacity) {
      expand_array(data.robots, data.robot_count, data.robot_capacity);
    }

    data.robots[data.robot_count].robot_id = id;
    data.robots[data.robot_count].type = type;
    data.robots[data.robot_count].current_location = location;
    data.robots[data.robot_count].battery = atof(battery.c_str());
    data.robots[data.robot_count].max_capacity = atoi(capacity.c_str());
    data.robots[data.robot_count].status = status;
    data.robots[data.robot_count].assigned_task = task;
    data.robot_count++;
  }

  file.close();
  return true;
}

// format OrderID,CustomerID,Status,ProductID:Qty|ProductID:Qty
bool load_orders(warehouse_data& data) {
  ifstream file("orders.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.orders;
  data.orders = nullptr;
  data.order_count = 0;
  data.order_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string id, customer, status, products;
    getline(ss, id, ',');
    getline(ss, customer, ',');
    getline(ss, status, ',');
    getline(ss, products);

    if (id.empty()) {
      continue;
    }

    if (data.order_count >= data.order_capacity) {
      expand_array(data.orders, data.order_count, data.order_capacity);
    }

    data.orders[data.order_count].order_id = id;
    data.orders[data.order_count].customer_id = customer;
    data.orders[data.order_count].status = status;
    data.orders[data.order_count].products = products;
    data.order_count++;
  }

  file.close();
  return true;
}

// format orderID,ProductID,RackID,Quantity
bool load_reservations(warehouse_data& data) {
  ifstream file("reservations.txt");
  if (!file.is_open()) {
    return false;
  }

  delete[] data.reservations;
  data.reservations = nullptr;
  data.reservation_count = 0;
  data.reservation_capacity = 0;

  string line;
  while (getline(file, line)) {
    strip_carriage_return(line);
    if (line.empty()) {
      continue;
    }

    stringstream ss(line);
    string order, product, rack, quantity;
    getline(ss, order, ',');
    getline(ss, product, ',');
    getline(ss, rack, ',');
    getline(ss, quantity);

    if (order.empty() || product.empty() || rack.empty() || quantity.empty()) {
      continue;
    }

    int qty = atoi(quantity.c_str());
    if (qty <= 0) {
      continue;
    }

    if (data.reservation_count >= data.reservation_capacity) {
      expand_array(data.reservations, data.reservation_count, data.reservation_capacity);
    }

    data.reservations[data.reservation_count].order_id = order;
    data.reservations[data.reservation_count].product_id = product;
    data.reservations[data.reservation_count].rack_id = rack;
    data.reservations[data.reservation_count].quantity = qty;
    data.reservation_count++;
  }

  file.close();
  return true;
}

// call all seven core file loaders gives false if any file failed to open
bool load_all_data(warehouse_data& data) {
  bool a = load_locations(data);
  bool b = load_pathways(data);
  bool c = load_products(data);
  bool d = load_racks(data);
  bool e = load_chargers(data);
  bool f = load_robots(data);
  bool g = load_orders(data);

  return (a && b && c && d && e && f && g);
}

// writes locations array back to locations.txt
bool save_locations(const warehouse_data& data) {
  ofstream file("locations.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.location_count; i++) {
    file << data.locations[i].location_id << ","
         << data.locations[i].type << ","
         << data.locations[i].name << endl;
  }

  file.close();
  return true;
}

// Writes pathways array back to pathways.txt
bool save_pathways(const warehouse_data& data) {
  ofstream file("pathways.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.pathway_count; i++) {
    file << data.pathways[i].location1 << ","
         << data.pathways[i].location2 << ","
         << data.pathways[i].distance << ","
         << data.pathways[i].status << endl;
  }

  file.close();
  return true;
}

// Writes products array back to products.txt
bool save_products(const warehouse_data& data) {
  ofstream file("products.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.product_count; i++) {
    file << data.products[i].product_id << ","
         << data.products[i].name << ","
         << data.products[i].unit_weight << ","
         << data.products[i].reorder_level << endl;
  }

  file.close();
  return true;
}

// Writes racks array back to racks.txt in CSV format.
bool save_racks(const warehouse_data& data) {
  ofstream file("racks.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.rack_count; i++) {
    file << data.racks[i].rack_id << ","
         << data.racks[i].location_id << ","
         << data.racks[i].product_id << ","
         << data.racks[i].total_quantity << ","
         << data.racks[i].reserved_quantity << endl;
  }

  file.close();
  return true;
}

// Writes chargers array back to chargers.txt
bool save_chargers(const warehouse_data& data) {
  ofstream file("chargers.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.charger_count; i++) {
    file << data.chargers[i].charging_station_id << ","
         << data.chargers[i].location_id << ","
         << data.chargers[i].total_slots << endl;
  }

  file.close();
  return true;
}

// Writes robots array back to robots.txt
bool save_robots(const warehouse_data& data) {
  ofstream file("robots.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.robot_count; i++) {
    file << data.robots[i].robot_id << ","
         << data.robots[i].type << ","
         << data.robots[i].current_location << ","
         << data.robots[i].battery << ","
         << data.robots[i].max_capacity << ","
         << data.robots[i].status << ","
         << data.robots[i].assigned_task << endl;
  }

  file.close();
  return true;
}

// Writes orders array back to orders.txt
bool save_orders(const warehouse_data& data) {
  ofstream file("orders.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.order_count; i++) {
    file << data.orders[i].order_id << ","
         << data.orders[i].customer_id << ","
         << data.orders[i].status << ","
         << data.orders[i].products << endl;
  }

  file.close();
  return true;
}

// Writes reservations array back to reservations.txt
bool save_reservations(const warehouse_data& data) {
  ofstream file("reservations.txt");
  if (!file.is_open()) {
    return false;
  }

  for (int i = 0; i < data.reservation_count; i++) {
    file << data.reservations[i].order_id << ","
         << data.reservations[i].product_id << ","
         << data.reservations[i].rack_id << ","
         << data.reservations[i].quantity << endl;
  }

  file.close();
  return true;
}

// calls all seven core file savers gives false if any file failed to write
bool save_all_data(const warehouse_data& data) {
  bool a = save_locations(data);
  bool b = save_pathways(data);
  bool c = save_products(data);
  bool d = save_racks(data);
  bool e = save_chargers(data);
  bool f = save_robots(data);
  bool g = save_orders(data);

  return (a && b && c && d && e && f && g);
}

// Releases all dynamically allocated record arrays and resets count to 0
void clear_warehouse_data(warehouse_data& data) {
  delete[] data.locations;
  delete[] data.pathways;
  delete[] data.products;
  delete[] data.racks;
  delete[] data.chargers;
  delete[] data.robots;
  delete[] data.orders;
  delete[] data.reservations;

  data.locations = nullptr;
  data.pathways = nullptr;
  data.products = nullptr;
  data.racks = nullptr;
  data.chargers = nullptr;
  data.robots = nullptr;
  data.orders = nullptr;
  data.reservations = nullptr;

  data.location_count = 0;
  data.pathway_count = 0;
  data.product_count = 0;
  data.rack_count = 0;
  data.charger_count = 0;
  data.robot_count = 0;
  data.order_count = 0;
  data.reservation_count = 0;

  data.location_capacity = 0;
  data.pathway_capacity = 0;
  data.product_capacity = 0;
  data.rack_capacity = 0;
  data.charger_capacity = 0;
  data.robot_capacity = 0;
  data.order_capacity = 0;
  data.reservation_capacity = 0;
}
