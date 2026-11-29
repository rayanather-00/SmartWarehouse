#include "Order.h"
#include <cstdlib>
#include <sstream>
#include "file_handler.h"
#include "Inventory.h"
#include "robot.h"

static string trim_order_str(const string& s) {
  int start = 0;
  int end = (int)s.length() - 1;
  while (start <= end &&
         (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
    start++;
  }
  while (end >= start &&
         (s[end] == ' ' || s[end] == '\t' || s[end] == '\r' || s[end] == '\n')) {
    end--;
  }
  if (start > end) {
    return "";
  }
  return s.substr(start, end - start + 1);
}

static bool is_valid_order_status(const string& status) {
  return status == "Pending" ||
         status == "Reserved" ||
         status == "Assigned" ||
         status == "Partially Fulfilled" ||
         status == "Completed" ||
         status == "Cancelled";
}

// ---------------- pending_order_queue ----------------

pending_order_queue::pending_order_queue() {
  front = nullptr;
  rear = nullptr;
  count = 0;
}

pending_order_queue::~pending_order_queue() {
  clear();
}

bool pending_order_queue::is_empty() const {
  return front == nullptr;
}

int pending_order_queue::get_size() const {
  return count;
}

void pending_order_queue::enqueue(customer_order* ord) {
  if (ord == nullptr) {
    return;
  }
  pending_queue_node* node = new pending_queue_node(ord);
  if (is_empty()) {
    front = node;
    rear = node;
  } else {
    rear->next = node;
    rear = node;
  }
  count++;
}

customer_order* pending_order_queue::dequeue() {
  if (is_empty()) {
    return nullptr;
  }
  pending_queue_node* temp = front;
  customer_order* ord = temp->order;
  front = front->next;
  if (front == nullptr) {
    rear = nullptr;
  }
  delete temp;
  count--;
  return ord;
}

customer_order* pending_order_queue::peek() const {
  if (is_empty()) {
    return nullptr;
  }
  return front->order;
}

bool pending_order_queue::remove_by_id(const string& order_id) {
  if (is_empty()) {
    return false;
  }

  pending_queue_node* prev = nullptr;
  pending_queue_node* curr = front;

  while (curr != nullptr) {
    if (curr->order != nullptr && curr->order->order_id == order_id) {
      if (prev == nullptr) {
        front = curr->next;
      } else {
        prev->next = curr->next;
      }
      if (curr == rear) {
        rear = prev;
      }
      delete curr;
      count--;
      return true;
    }
    prev = curr;
    curr = curr->next;
  }
  return false;
}

void pending_order_queue::display() const {
  if (is_empty()) {
    cout << "Pending order queue is empty.\n";
    return;
  }

  cout << "Pending Queue (Front -> Rear, size " << count << "): ";
  pending_queue_node* curr = front;
  while (curr != nullptr) {
    cout << "[" << curr->order->order_id << " | Cust: " << curr->order->customer_id << "]";
    if (curr->next != nullptr) {
      cout << " -> ";
    }
    curr = curr->next;
  }
  cout << endl;
}

void pending_order_queue::clear() {
  while (!is_empty()) {
    dequeue();
  }
}

// ---------------- order_manager ----------------

order_manager::order_manager() {}

order_manager::~order_manager() {
  pending_queue.clear();
  list_node<customer_order*>* curr = orders.head;
  while (curr != nullptr) {
    delete curr->data;
    curr = curr->next;
  }
  orders.clear();
}

customer_order* order_manager::search_order(const string& order_id) const {
  list_node<customer_order*>* curr = orders.head;
  while (curr != nullptr) {
    if (curr->data != nullptr && curr->data->order_id == order_id) {
      return curr->data;
    }
    curr = curr->next;
  }
  return nullptr;
}

bool order_manager::add_order(const string& order_id, const string& customer_id,
                              const string& status, bool enqueue_if_pending) {
  string oid = trim_order_str(order_id);
  string cid = trim_order_str(customer_id);
  string st = trim_order_str(status);

  if (oid.empty() || cid.empty()) {
    cout << "Error: Order ID and Customer ID cannot be empty.\n";
    return false;
  }
  if (search_order(oid) != nullptr) {
    cout << "Error: Duplicate Order ID '" << oid << "' rejected.\n";
    return false;
  }
  if (!is_valid_order_status(st)) {
    cout << "Error: Invalid order status '" << st << "' for order " << oid << ".\n";
    return false;
  }

  customer_order* new_ord = new customer_order(oid, cid, st);
  orders.insert_back(new_ord);

  if (st == "Pending" && enqueue_if_pending) {
    pending_queue.enqueue(new_ord);
  }
  return true;
}

bool order_manager::add_item(const string& order_id, const string& product_id,
                             int quantity, inventory& inv) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr) {
    cout << "Error: Order '" << order_id << "' not found.\n";
    return false;
  }
  if (ord->status != "Pending") {
    cout << "Error: Items can only be added to Pending orders. Order '"
         << order_id << "' is '" << ord->status << "'.\n";
    return false;
  }
  if (quantity <= 0) {
    cout << "Error: Quantity must be positive for product '" << product_id << "'.\n";
    return false;
  }

  string pid = trim_order_str(product_id);
  if (pid.empty() || inv.search_product(pid) == nullptr) {
    cout << "Error: Product '" << pid << "' does not exist in inventory.\n";
    return false;
  }

  list_node<order_item>* curr = ord->items.head;
  while (curr != nullptr) {
    if (curr->data.product_id == pid) {
      curr->data.required_qty += quantity;
      return true;
    }
    curr = curr->next;
  }

  ord->items.insert_back(order_item(pid, quantity, 0));
  return true;
}

bool order_manager::add_items(const string& order_id, const string* product_ids,
                              const int* quantities, int item_count, inventory& inv) {
  if (product_ids == nullptr || quantities == nullptr || item_count <= 0) {
    return false;
  }
  bool all_ok = true;
  for (int i = 0; i < item_count; i++) {
    if (!add_item(order_id, product_ids[i], quantities[i], inv)) {
      all_ok = false;
    }
  }
  return all_ok;
}

bool order_manager::enqueue_pending(customer_order* ord) {
  if (ord == nullptr || ord->status != "Pending") {
    return false;
  }
  pending_queue_node* curr = pending_queue.front;
  while (curr != nullptr) {
    if (curr->order == ord) {
      return false;
    }
    curr = curr->next;
  }
  pending_queue.enqueue(ord);
  return true;
}

bool order_manager::enqueue_pending_by_id(const string& order_id) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr) {
    cout << "Error: Order '" << order_id << "' not found.\n";
    return false;
  }
  if (ord->status != "Pending") {
    cout << "Error: Only Pending orders can be enqueued. Order '"
         << order_id << "' status is '" << ord->status << "'.\n";
    return false;
  }
  return enqueue_pending(ord);
}

void order_manager::display_pending_queue() const {
  pending_queue.display();
}

customer_order* order_manager::peek_pending_order() const {
  return pending_queue.peek();
}

int order_manager::get_pending_queue_size() const {
  return pending_queue.get_size();
}

bool order_manager::remove_from_pending_queue(const string& order_id) {
  return pending_queue.remove_by_id(order_id);
}

bool order_manager::cancel_order(const string& order_id, inventory* inv,
                                 fleet_manager* fm) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr) {
    cout << "Error: Order '" << order_id << "' not found.\n";
    return false;
  }

  if (ord->status == "Partially Fulfilled" || ord->status == "Completed") {
    cout << "Cannot cancel order '" << order_id << "': status is '" << ord->status << "'.\n";
    return false;
  }

  if (ord->status == "Cancelled") {
    cout << "Order '" << order_id << "' is already cancelled.\n";
    return false;
  }

  if (ord->status == "Assigned" && ord->trip_started) {
    cout << "Cannot cancel order '" << order_id << "': robot trip has already started.\n";
    return false;
  }

  if (ord->status == "Pending") {
    pending_queue.remove_by_id(order_id);
  } else if (ord->status == "Reserved" || ord->status == "Assigned") {
    if (inv != nullptr) {
      inv->release_reservations(order_id);
    }
    if (fm != nullptr && !ord->assigned_robot_id.empty()) {
      fm->releaseRobot(ord->assigned_robot_id);
      ord->assigned_robot_id = "";
    }
  }

  ord->status = "Cancelled";
  return true;
}

bool order_manager::mark_reserved(const string& order_id) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr) {
    return false;
  }
  if (ord->status == "Cancelled" || ord->status == "Completed") {
    return false;
  }
  pending_queue.remove_by_id(order_id);
  ord->status = "Reserved";
  return true;
}

bool order_manager::mark_assigned(const string& order_id, const string& robot_id) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr || robot_id.empty()) {
    return false;
  }
  if (ord->status == "Cancelled" || ord->status == "Completed") {
    return false;
  }
  pending_queue.remove_by_id(order_id);
  ord->assigned_robot_id = robot_id;
  ord->status = "Assigned";
  return true;
}

bool order_manager::mark_trip_started(const string& order_id) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr || ord->status != "Assigned") {
    return false;
  }
  ord->trip_started = true;
  return true;
}

bool order_manager::record_product_collection(const string& order_id,
                                              const string& product_id,
                                              int collected_qty) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr || collected_qty <= 0) {
    return false;
  }
  if (ord->status == "Cancelled" || ord->status == "Completed") {
    return false;
  }

  list_node<order_item>* curr = ord->items.head;
  while (curr != nullptr) {
    if (curr->data.product_id == product_id) {
      curr->data.delivered_qty += collected_qty;
      if (curr->data.delivered_qty > curr->data.required_qty) {
        curr->data.delivered_qty = curr->data.required_qty;
      }
      pending_queue.remove_by_id(order_id);
      return update_fulfillment_status(order_id);
    }
    curr = curr->next;
  }
  return false;
}

bool order_manager::update_fulfillment_status(const string& order_id) {
  customer_order* ord = search_order(order_id);
  if (ord == nullptr || ord->items.is_empty()) {
    return false;
  }

  bool any_delivered = false;
  bool all_completed = true;

  list_node<order_item>* curr = ord->items.head;
  while (curr != nullptr) {
    if (curr->data.delivered_qty > 0) {
      any_delivered = true;
    }
    if (curr->data.delivered_qty < curr->data.required_qty) {
      all_completed = false;
    }
    curr = curr->next;
  }

  if (all_completed) {
    ord->status = "Completed";
    pending_queue.remove_by_id(order_id);
  } else if (any_delivered) {
    ord->status = "Partially Fulfilled";
    pending_queue.remove_by_id(order_id);
  }
  return true;
}

void order_manager::display_pending_orders() const {
  bool any = false;
  list_node<customer_order*>* curr = orders.head;
  while (curr != nullptr) {
    if (curr->data->status == "Pending") {
      any = true;
      cout << "Order " << curr->data->order_id
           << " | Customer: " << curr->data->customer_id
           << " | Status: " << curr->data->status << endl;
    }
    curr = curr->next;
  }
  if (!any) {
    cout << "No pending orders.\n";
  }
}

void order_manager::display_completed_orders() const {
  bool any = false;
  list_node<customer_order*>* curr = orders.head;
  while (curr != nullptr) {
    if (curr->data->status == "Completed") {
      any = true;
      cout << "Order " << curr->data->order_id
           << " | Customer: " << curr->data->customer_id
           << " | Status: " << curr->data->status << endl;
    }
    curr = curr->next;
  }
  if (!any) {
    cout << "No completed orders.\n";
  }
}

void order_manager::display_all_orders() const {
  if (orders.is_empty()) {
    cout << "No customer orders.\n";
    return;
  }
  list_node<customer_order*>* curr = orders.head;
  while (curr != nullptr) {
    customer_order* ord = curr->data;
    cout << ord->order_id << " | Customer: " << ord->customer_id
         << " | Status: " << ord->status;
    if (!ord->assigned_robot_id.empty()) {
      cout << " | Robot: " << ord->assigned_robot_id;
    }
    cout << endl;
    curr = curr->next;
  }
}

bool order_manager::load_orders(warehouse_data& data, inventory& inv) {
  if (!::load_orders(data)) {
    cout << "Error: could not open orders.txt\n";
    return false;
  }

  for (int i = 0; i < data.order_count; i++) {
    string oid = trim_order_str(data.orders[i].order_id);
    string cid = trim_order_str(data.orders[i].customer_id);
    string status = trim_order_str(data.orders[i].status);
    if (status.empty()) {
      status = "Pending";
    }

    if (!add_order(oid, cid, status, true)) {
      continue;
    }

    customer_order* ord = search_order(oid);
    if (ord == nullptr) {
      continue;
    }

    string raw_items = trim_order_str(data.orders[i].products);
    string saved_status = ord->status;
    ord->status = "Pending";

    stringstream item_stream(raw_items);
    string token;
    while (getline(item_stream, token, '|')) {
      token = trim_order_str(token);
      if (token.empty()) {
        continue;
      }
      size_t colon_pos = token.find(':');
      if (colon_pos == string::npos) {
        continue;
      }
      string pid = trim_order_str(token.substr(0, colon_pos));
      int qty = atoi(trim_order_str(token.substr(colon_pos + 1)).c_str());
      add_item(oid, pid, qty, inv);
    }

    ord->status = saved_status;
    if (ord->status != "Pending") {
      pending_queue.remove_by_id(oid);
    }
  }

  return true;
}