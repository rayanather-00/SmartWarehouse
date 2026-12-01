#pragma once

#include <iostream>
#include <string>

#include "linkedList.h"

using namespace std;

class inventory;
class fleet_manager;
struct warehouse_data;

// stores one product and how many needed vs delivered
struct order_item {
  string product_id;
  int required_qty;
  int delivered_qty;

  order_item() : product_id(""), required_qty(0), delivered_qty(0) {}
  order_item(const string& pid, int req_qty, int del_qty = 0)
      : product_id(pid), required_qty(req_qty), delivered_qty(del_qty) {}

  bool operator==(const order_item& other) const {
    return product_id == other.product_id && required_qty == other.required_qty && delivered_qty == other.delivered_qty;
  }
};
// stores one full order with its items and current status
struct customer_order {
  string order_id;
  string customer_id;
  linkedList<order_item> items;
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
// custom queue only for pending orders shares same pointers as main list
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
  void push_front(customer_order* ord);
  void enqueue(customer_order* ord);
  customer_order* dequeue();
  customer_order* peek() const;
  bool remove_by_id(const string& order_id);
  void display() const;
  void clear();
};
// holds all orders in a linked list and pending ones in a queue
class order_manager {
 public:
  linkedList<customer_order*> orders;
  pending_order_queue pending_queue;

  order_manager();
  ~order_manager();

  bool load_orders(warehouse_data& data, inventory& inv);

  bool add_order(const string& order_id, const string& customer_id,
                 const string& status = "Pending", bool enqueue_if_pending = true);

  bool add_item(const string& order_id, const string& product_id, int quantity,
                inventory& inv);
  bool add_items(const string& order_id, const string* product_ids,
                 const int* quantities, int item_count, inventory& inv);

  customer_order* search_order(const string& order_id) const;
  bool enqueue_pending(customer_order* ord);
  bool enqueue_pending_by_id(const string& order_id);
  void display_pending_queue() const;
  customer_order* peek_pending_order() const;
  int get_pending_queue_size() const;

  bool cancel_order(const string& order_id, inventory* inv = nullptr,
                    fleet_manager* fm = nullptr);
  bool remove_from_pending_queue(const string& order_id);

  bool mark_reserved(const string& order_id);
  bool mark_assigned(const string& order_id, const string& robot_id);
  bool mark_trip_started(const string& order_id);
  bool record_product_collection(const string& order_id, const string& product_id,
                                 int collected_qty);
  bool update_fulfillment_status(const string& order_id);

  void display_pending_orders() const;
  void display_completed_orders() const;
  void display_all_orders() const;
};
