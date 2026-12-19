#include "core/UndoHistory.h"

#include <utility>

void UndoHistory::reset(std::string snapshot) {
    undoStack.clear();
    redoStack.clear();
    present = std::move(snapshot);
    saved   = present;
}

bool UndoHistory::record(std::string snapshot) {
    if (snapshot == present) {
        return false;   // 沒有真的改變（例如只是點了一下沒改到東西）
    }
    undoStack.push_back(std::move(present));
    if (static_cast<int>(undoStack.size()) > kMaxUndoSteps) {
        undoStack.pop_front();
    }
    redoStack.clear();
    present = std::move(snapshot);
    return true;
}

void UndoHistory::replaceCurrent(std::string snapshot) { present = std::move(snapshot); }

bool UndoHistory::canUndo() const { return !undoStack.empty(); }

bool UndoHistory::canRedo() const { return !redoStack.empty(); }

const std::string& UndoHistory::undo() {
    if (canUndo()) {
        redoStack.push_back(std::move(present));
        present = std::move(undoStack.back());
        undoStack.pop_back();
    }
    return present;
}

const std::string& UndoHistory::redo() {
    if (canRedo()) {
        undoStack.push_back(std::move(present));
        present = std::move(redoStack.back());
        redoStack.pop_back();
    }
    return present;
}

const std::string& UndoHistory::current() const { return present; }

void UndoHistory::markSaved() { saved = present; }

bool UndoHistory::isModified() const { return present != saved; }
