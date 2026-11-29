#pragma once

#include <iostream>
#include <string>
#include "linkedList.h"

using namespace std;

class inventory;
class fleet_manager;
struct warehouse_data;

struct order_item {
  string product_id;
  int required_qty;
  int delivered_qty;

  order_item() : product_id(""), required_qty(0), delivered_qty(0) {}
  order_item(const string& pid, int req_qty, int del_qty = 0)
      : product_id(pid), required_qty(req_qty), delivered_qty(del_qty) {}

  bool operator==(const order_item& other) const {
    return product_id == other.product_id &&
           required_qty == other.required_qty &&
           delivered_qty == other.delivered_qty;
  }
};

struct customer_order {
  string order_id;
  string customer_id;
  linkedList<order_item> items;
  // Valid statuses:
  // "Pending", "Reserved", "Assigned", "Partially Fulfilled", "Completed", "Cancelled"
  string status;
  string assigned_robot_id;
  bool trip_started;

  customer_order()
      : order_id(""),
        customer_id(""),
        status("Pending"),
        assigned_robot_id(""),
        trip_started(false) {}

  customer_order(const string& oid, const string& cid, const string& st = "Pending")
      : order_id(oid),
        customer_id(cid),
        status(st),
        assigned_robot_id(""),
        trip_started(false) {}
};

// Manual linked-list queue (front + rear pointers) holding Pending orders
struct pending_queue_node {
  customer_order* order;
  pending_queue_node* next;

  pending_queue_node(customer_order* ord) : order(ord), next(nullptr) {}
};

class pending_order_queue {
 public:
  pending_queue_node* front;
  pending_queue_node* rear;
  int count;

  pending_order_queue();
  ~pending_order_queue();

  bool is_empty() const;
  int get_size() const;
  void enqueue(customer_order* ord);
  customer_order* dequeue();
  customer_order* peek() const;
  bool remove_by_id(const string& order_id);  // O(n) linear scan
  void display() const;
  void clear();
};

class order_manager {
 public:
  linkedList<customer_order*> orders;
  pending_order_queue pending_queue;

  order_manager();
  ~order_manager();

  // 1. Load customer orders from file (enqueues Pending orders in file order)
  bool load_orders(warehouse_data& data, inventory& inv);

  // 2 & 12. Add a new customer order (prevents duplicate Order IDs)
  bool add_order(const string& order_id, const string& customer_id,
                 const string& status = "Pending", bool enqueue_if_pending = true);

  // 3. Add product(s) to a Pending order; validates product & positive qty; merges duplicates
  bool add_item(const string& order_id, const string& product_id, int quantity,
                inventory& inv);
  bool add_items(const string& order_id, const string* product_ids,
                 const int* quantities, int item_count, inventory& inv);

  // 4. Search for an order by ID
  customer_order* search_order(const string& order_id) const;

  // 5. Enqueue pending orders into the order queue
  bool enqueue_pending(customer_order* ord);
  bool enqueue_pending_by_id(const string& order_id);

  // 6 & 7. Queue inspection
  void display_pending_queue() const;
  customer_order* peek_pending_order() const;
  int get_pending_queue_size() const;

  // 8 & 9. Cancel order & remove from queue (releases reservations / frees robot if applicable)
  bool cancel_order(const string& order_id, inventory* inv = nullptr,
                    fleet_manager* fm = nullptr);
  bool remove_from_pending_queue(const string& order_id);

  // 10. Update order status after robot assignment and product collection
  bool mark_reserved(const string& order_id);
  bool mark_assigned(const string& order_id, const string& robot_id);
  bool mark_trip_started(const string& order_id);
  bool record_product_collection(const string& order_id, const string& product_id,
                                 int collected_qty);
  bool update_fulfillment_status(const string& order_id);

  // 11. Display completed and pending orders
  void display_pending_orders() const;
  void display_completed_orders() const;
  void display_all_orders() const;
};