#include "UndoManager.h"

#include <iostream>

using namespace std;

void undo_manager::recordQtyUpdate(const string& product_id, const string& rack_id, int old_qty, int new_qty) {
  undo_operation op;
  op.operation_type = "MANUAL_QTY_UPDATE";
  op.product_id = product_id;
  op.rack_id = rack_id;
  op.old_quantity = old_qty;
  op.new_quantity = new_qty;
  history.push(op);
}

void undo_manager::recordBlockPathway(const string& loc1, const string& loc2, const string& old_status) {
  undo_operation op;
  op.operation_type = "BLOCK_PATHWAY";
  op.loc1 = loc1;
  op.loc2 = loc2;
  op.old_status = old_status;
  history.push(op);
}

void undo_manager::recordMaintenance(const string& robot_id, const string& old_status) {
  undo_operation op;
  op.operation_type = "ROBOT_MAINTENANCE";
  op.robot_id = robot_id;
  op.old_status = old_status;
  history.push(op);
}

void undo_manager::displayLastOperation() {
  if (history.is_empty()) {
    cout << "No operations in undo history.\n";
    return;
  }

  undo_operation op;
  history.peek(op);

  cout << "Most recent operation: " << op.operation_type << endl;
  if (op.operation_type == "MANUAL_QTY_UPDATE") {
    cout << "  Product: " << op.product_id
         << " | Rack: " << op.rack_id
         << " | Old Qty: " << op.old_quantity
         << " | New Qty: " << op.new_quantity << endl;
  }
  else if (op.operation_type == "BLOCK_PATHWAY") {
    cout << "  Pathway: " << op.loc1 << " <-> " << op.loc2
         << " | Old Status: " << op.old_status << endl;
  }
  else if (op.operation_type == "ROBOT_MAINTENANCE") {
    cout << "  Robot: " << op.robot_id
         << " | Old Status: " << op.old_status << endl;
  }
}

bool undo_manager::undoLast(warehouse& w, inventory& inv, fleet_manager& fleet) {
  if (history.is_empty()) {
    cout << "Nothing to undo.\n";
    return false;
  }

  // peek first so if rejected it stays on the stack
  undo_operation op;
  history.peek(op);

  if (op.operation_type == "MANUAL_QTY_UPDATE") {
    avl_node* prod = inv.search_product(op.product_id);
    if (prod == nullptr) {
      cout << "Undo rejected: product " << op.product_id << " no longer exists.\n";
      return false;
    }

    rack_entry* target_rack = nullptr;
    list_node<rack_entry*>* curr = prod->racks.head;
    while (curr != nullptr) {
      if (curr->data->rack_id == op.rack_id) {
        target_rack = curr->data;
        break;
      }
      curr = curr->next;
    }

    if (target_rack == nullptr) {
      cout << "Undo rejected: rack entry " << op.rack_id << " no longer exists.\n";
      return false;
    }
    if (op.old_quantity < target_rack->reserved_quantity) {
      cout << "Undo rejected: restored quantity (" << op.old_quantity
           << ") is lower than reserved quantity (" << target_rack->reserved_quantity << ").\n";
      return false;
    }

    inv.update_quantity(op.product_id, op.rack_id, op.old_quantity);
    undo_operation removed;
    history.pop(removed);
    cout << "Undo complete: restored " << op.product_id << " in " << op.rack_id
         << " to quantity " << op.old_quantity << ".\n";
    return true;
  }
  else if (op.operation_type == "BLOCK_PATHWAY") {
    // never rejected, reopens the pathway
    w.reopenPathway(op.loc1, op.loc2);
    undo_operation removed;
    history.pop(removed);
    cout << "Undo complete: reopened pathway " << op.loc1 << " <-> " << op.loc2 << ".\n";
    return true;
  }
  else if (op.operation_type == "ROBOT_MAINTENANCE") {
    robot* r = fleet.searchRobot(op.robot_id);
    if (r == nullptr) {
      cout << "Undo rejected: robot " << op.robot_id << " no longer exists.\n";
      return false;
    }
    if (!r->assigned_task.empty() || r->status == "Assigned") {
      cout << "Undo rejected: robot " << op.robot_id << " now has an active task.\n";
      return false;
    }
    if (r->status == "Charging" || r->status == "Waiting for Charging") {
      cout << "Undo rejected: robot " << op.robot_id << " is currently charging/waiting.\n";
      return false;
    }

    r->status = op.old_status;
    undo_operation removed;
    history.pop(removed);
    cout << "Undo complete: restored robot " << op.robot_id << " status to " << op.old_status << ".\n";
    return true;
  }

  cout << "Unknown operation type in undo stack.\n";
  return false;
}

bool undo_manager::discardTop() {
  if (history.is_empty()) {
    cout << "Undo stack is empty.\n";
    return false;
  }
  undo_operation removed;
  history.pop(removed);
  cout << "Discarded top undo entry (" << removed.operation_type << ").\n";
  return true;
}
