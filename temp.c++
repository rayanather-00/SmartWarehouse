#include <iostream>
#include "Order.h"
#include "Inventory.h"
#include "file_handler.h"

using namespace std;

int main() {
  inventory inv;
  order_manager om;
  warehouse_data data;

  // Load products (and racks/reservations if you want)
  if (!load_products(data)) {
    cout << "Failed to load products.txt\n";
    return 1;
  }
  for (int i = 0; i < data.product_count; i++) {
    inv.insert_product(
        data.products[i].product_id,
        data.products[i].name,
        data.products[i].unit_weight,
        data.products[i].reorder_level);
  }

  cout << "--- LOAD ORDERS ---\n";
  om.load_orders(data, inv);
  om.display_pending_queue();

  cout << "\n--- ADD ORDER & DUPLICATE CHECK ---\n";
  cout << "Add O201: " << (om.add_order("O201", "CU20") ? "OK" : "FAIL") << endl;
  cout << "Add duplicate O201: " << (om.add_order("O201", "CU21") ? "OK" : "REJECTED") << endl;

  cout << "\n--- ADD ITEMS & MERGE ---\n";
  cout << "Add P101 x 2: " << (om.add_item("O201", "P101", 2, inv) ? "OK" : "FAIL") << endl;
  cout << "Merge P101 x 3: " << (om.add_item("O201", "P101", 3, inv) ? "OK" : "FAIL") << endl;
  cout << "Invalid qty 0: " << (om.add_item("O201", "P101", 0, inv) ? "OK" : "REJECTED") << endl;
  cout << "Unknown product: " << (om.add_item("O201", "P999", 1, inv) ? "OK" : "REJECTED") << endl;

  customer_order* o201 = om.search_order("O201");
  if (o201 != nullptr && o201->items.head != nullptr) {
    cout << "O201 P101 merged qty: " << o201->items.head->data.required_qty << endl;
  }

  cout << "\n--- PEEK, SIZE & MID-QUEUE CANCEL ---\n";
  if (om.peek_pending_order() != nullptr) {
    cout << "Front pending order: " << om.peek_pending_order()->order_id << endl;
  }
  cout << "Queue size before cancel: " << om.get_pending_queue_size() << endl;

  om.cancel_order("O102", &inv, nullptr);
  om.display_pending_queue();
  cout << "Queue size after cancelling O102: " << om.get_pending_queue_size() << endl;

  cout << "\n--- STATUS UPDATES & COLLECTION ---\n";
  om.mark_reserved("O101");
  om.mark_assigned("O101", "R01");
  om.display_pending_queue();

  customer_order* o101 = om.search_order("O101");
  if (o101 != nullptr && o101->items.head != nullptr) {
    string pid = o101->items.head->data.product_id;
    int req = o101->items.head->data.required_qty;
    om.record_product_collection("O101", pid, 2);
    cout << "O101 status after partial collection: " << o101->status << endl;
    om.record_product_collection("O101", pid, req - 2);
    cout << "O101 status after full collection: " << o101->status << endl;
  }

  cout << "\n--- DISPLAY PENDING & COMPLETED ---\n";
  om.display_pending_orders();
  om.display_completed_orders();

  clear_warehouse_data(data);
  return 0;
}