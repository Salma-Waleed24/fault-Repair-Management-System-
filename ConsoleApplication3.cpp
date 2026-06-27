#define _CRT_SECURE_NO_WARNINGS
// ============================================================
//   Fault Repair Management System
//   Language  : C++
//
//   Task 1    : Fault Reporting       -> Queue (Linked List)
//   Task 2    : Fault Processing      -> Dequeue
//   Task 3    : Repair Process Mgmt   -> Stack
//   Task 4    : Fault Status Tracking
//   Task 5    : Fault History         -> Linked List + CSV
// ============================================================

// Standard libraries used throughout the program
#include <iostream>   // cin, cout
#include <string>     // string type
#include <ctime>      // time(), strftime() for timestamps
#include <fstream>    // ofstream for CSV export
#include <stack>      // STL stack used in repair process
#include <limits>     // numeric_limits for input buffer clearing

using namespace std;

// ════════════════════════════════════════════════════════════════
//  ENUM
// ════════════════════════════════════════════════════════════════

// Enum that represents the three possible lifecycle states of a fault.
// Every fault starts as PENDING, moves to IN_PROGRESS when picked up,
// and finally becomes RESOLVED after the repair steps are completed.
enum FaultStatus { PENDING, IN_PROGRESS, RESOLVED };

// Converts a FaultStatus enum value into a human-readable string
// so it can be printed to the console or written to a file.
string statusToString(FaultStatus s) {
    switch (s) {
    case PENDING:     return "Pending";
    case IN_PROGRESS: return "In Progress";
    case RESOLVED:    return "Resolved";
    default:          return "Unknown";
    }
}

// Converts an integer severity level (1, 2, or 3) into a
// descriptive label that is easier for the user to understand.
string severityToString(int s) {
    if (s == 3) return "High";
    if (s == 2) return "Medium";
    return "Low";
}

// ════════════════════════════════════════════════════════════════
//  STRUCTS
// ════════════════════════════════════════════════════════════════

// Represents a single fault report.
// Each Fault node holds all its data plus a pointer to the next
// node, making the queue a singly-linked list.
struct Fault {
    int         id;                  // Unique auto-assigned identifier
    string      location;            // Where the fault occurred
    int         severity;            // 1 = Low, 2 = Medium, 3 = High
    string      description;         // Free-text description of the problem
    FaultStatus status;              // Current lifecycle state
    string      timestamp;           // Date/time the fault was reported

    // These two fields stay empty until the fault is fully resolved
    string      resolutionSummary;   // All executed repair steps as one string
    string      completionTime;      // Date/time the repair was finished

    Fault* next;                     // Pointer to the next fault in the linked list
};

// Wraps the fault linked list with front/rear pointers and a counter.
// front  -> node to be processed next (oldest entry)
// rear   -> node most recently added  (newest entry)
// count  -> total number of faults currently in the queue
struct FaultQueue {
    Fault* front;
    Fault* rear;
    int    count;
};

// A node in the resolved-fault history linked list.
// Stores a full copy of the Fault data (not a pointer) so the
// history remains valid even if the original queue node changes.
struct HistoryNode {
    Fault        data;   // Complete snapshot of the resolved fault
    HistoryNode* next;   // Pointer to the previous history entry
};

// Holds the two stacks used during a single repair session.
// pendingSteps  -> steps the technician has planned but not yet run
// executedSteps -> steps that have already been carried out
// The stack structure enables the undo feature: the last executed
// step sits on top of executedSteps and can be popped back to pending.
struct RepairProcess {
    stack<string> pendingSteps;
    stack<string> executedSteps;
};

// ════════════════════════════════════════════════════════════════
//  GLOBAL VARIABLES
// ════════════════════════════════════════════════════════════════

// The one and only fault queue used throughout the whole program.
// Initialised with NULL pointers and a count of zero (empty queue).
FaultQueue faultQueue = { NULL, NULL, 0 };

// Head of the history linked list. New resolved faults are inserted
// at the front, so the most recently resolved fault is always first.
HistoryNode* historyHead = NULL;

// Running total of how many faults have been resolved so far.
int historyCount = 0;

// Counter that gives each new fault a unique, ever-increasing ID.
// Starts at 1 and is incremented every time a fault is submitted.
int nextID = 1;

// ════════════════════════════════════════════════════════════════
//  HELPER FUNCTIONS
// ════════════════════════════════════════════════════════════════

// Captures the current local date and time and returns it as a
// formatted string "YYYY-MM-DD HH:MM:SS".
// Used to stamp faults when they are reported and when they are resolved.
string currentTimestamp() {
    time_t now = time(0);         // Get the current time as a time_t value

    char buf[30];                 // Buffer large enough for the formatted string

    // Format the time value into buf using the given pattern
    strftime(buf, sizeof(buf),
        "%Y-%m-%d %H:%M:%S",
        localtime(&now));

    return string(buf);
}

// Prints a horizontal divider line made of a repeated character.
// Default is '-' repeated 50 times.
// Used purely for visual formatting in the console menus.
void separator(char ch = '-', int len = 50) {
    for (int i = 0; i < len; i++)
        cout << ch;

    cout << "\n";
}

// Prints all stored fields of a single fault to the console.
// If the fault is RESOLVED, it additionally prints the completion
// time and breaks the resolution summary string into numbered steps.
void printFault(Fault* f) {

    cout << "  ID          : " << f->id << "\n";
    cout << "  Location    : " << f->location << "\n";
    cout << "  Severity    : " << severityToString(f->severity) << "\n";
    cout << "  Description : " << f->description << "\n";
    cout << "  Status      : " << statusToString(f->status) << "\n";
    cout << "  Reported At : " << f->timestamp << "\n";

    // Resolution details are only available after the fault is closed
    if (f->status == RESOLVED) {

        cout << "  Completed At: " << f->completionTime << "\n";

        // The resolutionSummary is stored as a single string where each
        // step is separated by "-> ".  We parse that string here and
        // print every step on its own numbered line for readability.
        cout << "  Resolution Steps:\n";

        if (f->resolutionSummary.empty()) {
            // Guard against faults that were resolved with no steps recorded
            cout << "    (no steps recorded)\n";
        }
        else {
            string summary = f->resolutionSummary;
            int stepNum = 1;
            size_t pos = 0;

            // Walk through the summary string, finding each "-> " separator
            while ((pos = summary.find("-> ")) != string::npos) {

                // Discard everything up to and including the "-> " marker
                summary = summary.substr(pos + 3);

                // The next "-> " marks the start of the following step
                size_t nextStep = summary.find("-> ");

                // Extract just this step's text (up to the next separator,
                // or the rest of the string if this is the last step)
                string step = summary.substr(0, nextStep);

                // Strip any trailing spaces left by buildSummary
                while (!step.empty() && step.back() == ' ')
                    step.pop_back();

                // Only print non-empty steps
                if (!step.empty())
                    cout << "    " << stepNum++ << ". " << step << "\n";
            }
        }
    }
}

// ════════════════════════════════════════════════════════════════
//  SAFE INPUT FUNCTIONS
// ════════════════════════════════════════════════════════════════

// Reads one integer from stdin.
// Returns true and stores the value in 'out' on success.
// Returns false if the user types non-numeric input, and resets
// the stream so the next read works correctly.
bool safeReadInt(int& out) {

    cin >> out;

    // cin.fail() is true when the extraction fails (e.g. user typed "abc")
    if (cin.fail()) {

        cin.clear();   // Clear the error flag so cin is usable again

        // Discard all remaining characters in the buffer up to the newline
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        return false;
    }

    // Even on success we must flush the newline left in the buffer,
    // otherwise the next getline() call would read an empty string.
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    return true;
}

// Reads a full line of text (including spaces) from stdin and
// returns it as a string.  Works correctly after safeReadInt()
// because safeReadInt() already flushed the newline.
string safeReadLine() {

    string line;

    getline(cin, line);

    return line;
}

// ════════════════════════════════════════════════════════════════
//  TASK 1 — FAULT REPORTING (QUEUE)
// ════════════════════════════════════════════════════════════════

// Creates a new Fault node from the provided data and appends it
// to the rear of the fault queue (standard FIFO enqueue operation).
// Prints a confirmation message with the assigned ID and queue position.
void enqueueFault(int id,
    string location,
    int severity,
    string description) {

    // Allocate a new Fault node on the heap
    Fault* newFault = new Fault;

    // Fill in the data fields
    newFault->id = id;
    newFault->location = location;
    newFault->severity = severity;
    newFault->description = description;

    // Every new fault begins its lifecycle in the PENDING state
    newFault->status = PENDING;

    // Capture the exact date/time of submission
    newFault->timestamp = currentTimestamp();

    // Resolution fields are left blank until the repair is completed
    newFault->resolutionSummary = "";
    newFault->completionTime = "";

    // The new node will be the last in the list, so its next pointer is NULL
    newFault->next = NULL;

    // If the queue was empty, both front and rear point to the new node
    if (faultQueue.rear == NULL) {

        faultQueue.front = faultQueue.rear = newFault;
    }
    // Otherwise link the current rear node to the new one and advance rear
    else {

        faultQueue.rear->next = newFault;
        faultQueue.rear = newFault;
    }

    faultQueue.count++;

    // Confirm submission to the user
    separator();
    cout << "  Fault submitted successfully!\n";
    cout << "  Assigned ID      : " << id << "\n";
    cout << "  Position in Queue: " << faultQueue.count << "\n";
    separator();
}

// Collects and validates fault data from the user, then calls
// enqueueFault() to add it to the queue.
// Validation rules:
//   - Location must not be empty
//   - Severity must be 1, 2, or 3
//   - Description must be at least 5 characters long
void submitFault() {

    string location, description;
    int severity;

    cout << "  Enter Location: ";
    location = safeReadLine();

    // Reject blank location
    if (location.empty()) {
        cout << "  Error: Location cannot be empty!\n";
        return;
    }

    cout << "  Severity (1=Low, 2=Medium, 3=High): ";

    // safeReadInt returns false on bad input; range check catches out-of-range values
    if (!safeReadInt(severity) || severity < 1 || severity > 3) {
        cout << "  Error: Invalid severity!\n";
        return;
    }

    cout << "  Enter Description (min 5 chars): ";
    description = safeReadLine();

    // Minimum length check to ensure meaningful descriptions
    if ((int)description.length() < 5) {
        cout << "  Error: Description too short!\n";
        return;
    }

    // All validation passed — add the fault and increment the global ID counter
    enqueueFault(nextID++, location, severity, description);
}

// Iterates through the entire fault queue and prints every fault's
// details using printFault().  Shows a message if the queue is empty.
void viewAllFaults() {

    separator('=');
    cout << "  ALL FAULTS IN QUEUE  (Total: " << faultQueue.count << ")\n";
    separator('=');

    // Nothing to display
    if (faultQueue.front == NULL) {
        cout << "  No faults available.\n";
        separator('=');
        return;
    }

    Fault* current = faultQueue.front;
    int num = 1;

    // Walk the linked list from front to rear
    while (current != NULL) {
        cout << "  Fault #" << num++ << "\n";
        printFault(current);
        separator();
        current = current->next;
    }
}

// Prompts the user for a fault ID and searches the queue for a
// matching node.  Prints the fault details if found, or an error message.
void searchFaultByID() {

    cout << "  Enter Fault ID: ";
    int id;

    if (!safeReadInt(id)) {
        cout << "  Error: Invalid ID!\n";
        return;
    }

    Fault* current = faultQueue.front;

    // Linear search through the queue
    while (current != NULL) {

        if (current->id == id) {    // Match found
            separator();
            printFault(current);
            separator();
            return;
        }

        current = current->next;
    }

    cout << "  Fault not found.\n";
}

// ════════════════════════════════════════════════════════════════
//  TASK 2 — FAULT PROCESSING (DEQUEUE)
// ════════════════════════════════════════════════════════════════

// Searches the fault queue and returns a pointer to the fault that
// should be processed next.
//
// selectedId == -1  ->  Automatic mode: finds the highest-severity PENDING fault.
// selectedId != -1  ->  Manual mode: finds the PENDING fault with that exact ID.
//
// In both modes, if any fault is already IN_PROGRESS the function
// sets *in_progress = true and returns nullptr, blocking a second repair.
Fault* findNode(int selectedId, bool* in_progress) {

    Fault* originalHead = faultQueue.front;

    // ── Automatic mode ──────────────────────────────────────────
    if (selectedId == -1) {

        Fault* maxNode = nullptr;   // Will hold the highest-severity candidate

        while (originalHead != nullptr) {

            // If any fault is already being repaired, block further processing
            if (originalHead->status == IN_PROGRESS) {
                *in_progress = true;
                break;
            }

            // Skip faults that are not waiting to be picked up
            if (originalHead->status != PENDING) {
                originalHead = originalHead->next;
                continue;
            }

            // Update maxNode whenever we find a fault with higher severity
            if (!maxNode || originalHead->severity > maxNode->severity) {
                maxNode = originalHead;
            }

            originalHead = originalHead->next;
        }

        // Return the highest-severity pending fault (or nullptr if none found)
        originalHead = maxNode;
    }

    // ── Manual mode ─────────────────────────────────────────────
    else {

        Fault* tempNode = nullptr;   // Will hold the fault matching the given ID

        while (originalHead != nullptr) {

            // Same IN_PROGRESS guard as in automatic mode
            if (originalHead->status == IN_PROGRESS) {
                *in_progress = true;
                break;
            }

            // Skip non-pending faults
            if (originalHead->status != PENDING) {
                originalHead = originalHead->next;
                continue;
            }

            // Record the fault if its ID matches the user's selection
            if (originalHead->id == selectedId)
                tempNode = originalHead;

            originalHead = originalHead->next;
        }

        // Return the matched fault (or nullptr if the ID was not found)
        originalHead = tempNode;
    }

    return originalHead;
}

// Presents a sub-menu that lets the user choose automatic or manual
// fault selection, then marks the chosen fault as IN_PROGRESS so it
// can be picked up by the repair menu (Task 3).
void priorityFaultProcessing() {

    Fault* originalHead = faultQueue.front;

    // Nothing to process if the queue is empty
    if (originalHead == nullptr) {
        cout << "System Alert: No pending faults to process.\n";
        return;
    }

    int choice;

    cout << "\n--- Fault Processing ---\n";
    cout << "1. Automatic Mode (System selects highest priority)\n";
    cout << "2. Manual Mode   (You specify the Fault ID)\n";
    cout << "Enter Choice: ";

    if (!safeReadInt(choice)) {
        cout << "Invalid choice.\n";
        return;
    }

    if (choice != 1 && choice != 2) {
        cout << "Invalid choice.\n";
        return;
    }

    // In manual mode we need the technician to supply the target fault ID
    int selectedID = -1;
    if (choice == 2) {
        cout << "\nEnter the Fault ID to process: ";
        if (!safeReadInt(selectedID)) {
            cout << "Invalid ID.\n";
            return;
        }
    }

    bool in_progress = false;

    // Ask findNode to locate the appropriate fault
    Fault* update = findNode(selectedID, &in_progress);

    // Block if another fault is already being worked on
    if (in_progress) {
        cout << "Can't Process Another Node While one is already being processed";
        return;
    }

    // ID not found or no pending faults exist
    if (!update) {
        cout << "Couldn't Find the fault" << endl;
        return;
    }

    // Confirm which fault was selected and how
    if (choice == 1) {
        cout << "\n[System Decision]: Highest priority fault identified.\n";
        cout << ">> Now processing Fault ID: " << update->id
            << " at " << update->location << "\n";
    }
    else {
        cout << "Manual Override: Processing Fault ID " << update->id << "...\n";
    }

    // Advance the fault's status so the repair menu can act on it
    update->status = IN_PROGRESS;

    cout << "\nTask sent to the maintenance queue successfully.\n";
}

// ════════════════════════════════════════════════════════════════
//  TASK 3 — REPAIR PROCESS MANAGEMENT  (Stack)
// ════════════════════════════════════════════════════════════════

// Builds a single summary string from the executedSteps stack.
// The stack is LIFO, so the most recently executed step is on top.
// We reverse the stack first so the summary is written in chronological
// order (oldest step first), matching the order the technician added them.
// Each step is prefixed with "-> " as a separator for later parsing.
string buildSummary(stack<string> st) {

    // Reverse the stack: pop every element into a temporary stack.
    // After this loop, 'reversed' has the oldest step on top.
    stack<string> reversed;
    while (!st.empty()) {
        reversed.push(st.top());
        st.pop();
    }

    // Build the summary by reading from oldest to newest
    string summary = "";
    while (!reversed.empty()) {
        summary += "-> " + reversed.top() + " ";
        reversed.pop();
    }

    return summary;
}

// Interactive menu that lets the technician manage repair steps for
// a fault that is currently IN_PROGRESS.
// Uses two stacks (pendingSteps and executedSteps) inside RepairProcess:
//   [1] Add step     -> push onto pendingSteps
//   [2] Execute step -> move the oldest pending step to executedSteps
//   [3] Undo step    -> move the most recently executed step back to pending
//   [4] View steps   -> display executedSteps in chronological order
//   [0] Finish       -> return to repairFault() to close the fault
void repairProcessMenu(RepairProcess& rp) {
    int choice;
    string step;

    do {
        cout << "\n";
        separator('=');
        cout << "         REPAIR STEPS MENU\n";
        separator('=');
        cout << "  [1]  Add Pending Step\n";
        cout << "  [2]  Execute Next Step  \n";//(Pop pending -> Push executed)
        cout << "  [3]  Undo Last Step     \n";//(Pop executed -> Push pending)
        cout << "  [4]  View Executed Steps\n";
        separator('-');
        cout << "  [0]  Finish Repair\n";
        separator('=');
        cout << "  Choice: ";

        if (!safeReadInt(choice)) choice = -1;

        switch (choice) {

            // ── Case 1: Add a new planned step to the pending stack ──────────
        case 1:
            cout << "  Enter step description: ";
            step = safeReadLine();
            if (!step.empty()) {
                // Push onto the pending stack; steps added later sit on top
                rp.pendingSteps.push(step);
                cout << "  Step added to pending.\n";
            }
            break;

            // ── Case 2: Execute the next pending step ────────────────────────
            // Because pendingSteps is a stack (LIFO), the most recently added
            // step would normally come out first.  We want FIFO behaviour here
            // (execute the step that was added first), so we reverse the stack,
            // take the new top (which is the oldest step), then restore the rest.
        case 2:
            if (!rp.pendingSteps.empty()) {

                // Step 1: Reverse the pending stack into a temporary stack.
                //         After this, 'reversed.top()' is the oldest step.
                stack<string> reversed;
                while (!rp.pendingSteps.empty()) {
                    reversed.push(rp.pendingSteps.top());
                    rp.pendingSteps.pop();
                }

                // Step 2: Take the oldest step (now on top of 'reversed')
                step = reversed.top();
                reversed.pop();

                // Step 3: Push it onto the executed stack to mark it done
                rp.executedSteps.push(step);
                cout << "  Executed: " << step << "\n";

                // Step 4: Push the remaining steps back onto pendingSteps.
                //         Because 'reversed' still holds them in reversed order,
                //         pushing them back recreates the original stack order.
                while (!reversed.empty()) {
                    rp.pendingSteps.push(reversed.top());
                    reversed.pop();
                }
            }
            else {
                cout << "  No pending steps!\n";
            }
            break;

            // ── Case 3: Undo the last executed step ──────────────────────────
            // executedSteps.top() is always the most recently executed step,
            // so we simply pop it and push it back onto the pending stack.
            // No reversal needed here — undo always targets the last action.
        case 3:
            if (!rp.executedSteps.empty()) {
                step = rp.executedSteps.top();   // Most recently executed step
                rp.executedSteps.pop();
                rp.pendingSteps.push(step);       // Return it to pending
                cout << "  Undo: moved back -> " << step << "\n";
            }
            else {
                cout << "  Nothing to undo!\n";
            }
            break;

            // ── Case 4: Display all executed steps in chronological order ─────
            // The executed stack is LIFO, so the first step that was executed
            // sits at the bottom.  We reverse it into a temporary stack so we
            // can print from bottom (oldest) to top (newest) without modifying
            // the original executedSteps stack.
        case 4:
            if (rp.executedSteps.empty()) {
                cout << "  No executed steps yet.\n";
                break;
            }
            separator();
            cout << "  Executed Steps:\n";
            {
                // Copy executedSteps so we do not destroy the original
                stack<string> temp = rp.executedSteps;

                // Reverse the copy: oldest step ends up on top of 'reversed'
                stack<string> reversed;
                while (!temp.empty()) {
                    reversed.push(temp.top());
                    temp.pop();
                }

                // Print steps from oldest (1) to newest
                int i = 1;
                while (!reversed.empty()) {
                    cout << "  " << i++ << ". " << reversed.top() << "\n";
                    reversed.pop();
                }
            }
            separator();
            break;

            // ── Case 0: Exit the repair menu ─────────────────────────────────
        case 0:
            // Warn if the technician finished without executing any steps
            if (rp.executedSteps.empty()) {
                cout << "  Warning: No steps were executed!\n";
            }
            break;

        default:
            cout << "  Invalid option!\n";
        }

    } while (choice != 0);
}

// Prompts the user for a fault ID, ensures it is IN_PROGRESS,
// then opens the repair step menu.  After the menu exits, it:
//   1. Builds the resolution summary from the executed steps
//   2. Records the completion timestamp
//   3. Marks the fault as RESOLVED
//   4. Copies the fault into the history linked list (prepend)
void repairFault() {

    cout << "  Enter Fault ID to repair: ";
    int id;

    if (!safeReadInt(id)) {
        cout << "  Error: Invalid ID!\n";
        return;
    }

    Fault* current = faultQueue.front;

    // Search the queue for a fault with the given ID
    while (current != NULL) {

        if (current->id == id) {

            // The fault must have been sent to processing first
            if (current->status != IN_PROGRESS) {
                cout << "  Error: Fault must be IN PROGRESS first!\n";
                cout << "  Go to [2] Process Fault first.\n";
                return;
            }

            // Open the interactive repair step menu
            RepairProcess rp;
            repairProcessMenu(rp);

            // Persist a summary of what was done and when
            current->resolutionSummary = buildSummary(rp.executedSteps);
            current->completionTime = currentTimestamp();
            current->status = RESOLVED;

            // Prepend a copy of this fault to the history linked list.
            // Prepending keeps the most recently resolved fault at the head.
            HistoryNode* newNode = new HistoryNode;
            newNode->data = *current;     // Full copy of the Fault struct
            newNode->next = historyHead;  // Link to the previous head
            historyHead = newNode;      // New node becomes the new head
            historyCount++;

            separator();
            cout << "  Fault ID " << id << " marked as RESOLVED!\n";
            cout << "  Added to history.\n";
            separator();
            return;
        }

        current = current->next;
    }

    cout << "  Fault not found.\n";
}

// ════════════════════════════════════════════════════════════════
//  TASK 4 — FAULT STATUS TRACKING
// ════════════════════════════════════════════════════════════════

// Looks up a single fault by ID and prints its current status.
// Searches the active queue first; if not found there, falls back
// to the history list (which only contains RESOLVED faults).
void viewStatus() {

    cout << "  Enter Fault ID: ";
    int id;

    if (!safeReadInt(id)) {
        cout << "  Error: Invalid ID!\n";
        return;
    }

    // ── Search the active queue (PENDING or IN_PROGRESS faults) ──
    Fault* current = faultQueue.front;
    while (current != NULL) {
        if (current->id == id) {
            separator();
            cout << "  Fault ID " << id << " -> Status: "
                << statusToString(current->status) << "\n";
            separator();
            return;
        }
        current = current->next;
    }

    // ── Fall back to the history list (RESOLVED faults) ──────────
    HistoryNode* h = historyHead;
    while (h != NULL) {
        if (h->data.id == id) {
            separator();
            cout << "  Fault ID " << id << " -> Status: "
                << statusToString(h->data.status) << "\n";
            separator();
            return;
        }
        h = h->next;
    }

    cout << "  Fault not found.\n";
}

// Prints a compact status overview of every fault in the system:
// first all active (PENDING / IN_PROGRESS) faults from the queue,
// then all resolved faults from the history linked list.
void viewAllStatuses() {

    separator('=');
    cout << "  FULL STATUS OVERVIEW\n";
    separator('=');

    // ── Active faults ────────────────────────────────────────────
    cout << "  --- Pending / In Progress ---\n";
    if (faultQueue.front == NULL) {
        cout << "  No faults in queue.\n";
    }
    else {
        Fault* c = faultQueue.front;
        while (c != NULL) {
            // Skip faults that have already been resolved and moved to history
            if (c->status == RESOLVED) { c = c->next; continue; }
            cout << "  ID: " << c->id
                << "  |  " << c->location
                << "  |  " << statusToString(c->status) << "\n";
            c = c->next;
        }
    }

    // ── Resolved faults ──────────────────────────────────────────
    separator('-');
    cout << "  --- Resolved (History) ---\n";
    if (historyHead == NULL) {
        cout << "  No resolved faults yet.\n";
    }
    else {
        HistoryNode* h = historyHead;
        while (h != NULL) {
            // Defensive check: history should only contain RESOLVED faults
            if (h->data.status != RESOLVED) { h = h->next; continue; }
            cout << "  ID: " << h->data.id
                << "  |  " << h->data.location
                << "  |  Resolved\n";
            h = h->next;
        }
    }

    separator('=');
}

// ════════════════════════════════════════════════════════════════
//  TASK 5 — FAULT HISTORY
// ════════════════════════════════════════════════════════════════

// Iterates through the history linked list and prints the full
// details of every resolved fault, including the numbered steps.
// The most recently resolved fault appears first (list is prepended).
void viewHistory() {

    separator('=');
    cout << "  FAULT HISTORY  (Total Resolved: " << historyCount << ")\n";
    separator('=');

    if (historyHead == NULL) {
        cout << "  No resolved faults yet.\n";
        separator('=');
        return;
    }

    HistoryNode* current = historyHead;
    int num = 1;

    // Walk from the most recently resolved fault to the oldest
    while (current != NULL) {
        cout << "  Record #" << num++ << "\n";
        printFault(&current->data);   // printFault handles the step parsing
        separator();
        current = current->next;
    }
}

// Searches the history linked list for a fault with the given ID
// and prints its full details if found.
void searchHistoryByID() {

    cout << "  Enter Fault ID: ";
    int id;

    if (!safeReadInt(id)) {
        cout << "  Error: Invalid ID!\n";
        return;
    }

    HistoryNode* current = historyHead;

    while (current != NULL) {
        if (current->data.id == id) {
            separator();
            cout << "  History Record Found:\n";
            separator();
            printFault(&current->data);
            separator();
            return;
        }
        current = current->next;
    }

    cout << "  Not found in history.\n";
}

// Writes all resolved faults from the history linked list to a CSV
// file named "history_export.csv" in the current working directory.
// Commas inside description and resolution fields are replaced with
// semicolons so they do not break the CSV column structure.
void exportHistoryToCSV() {

    if (historyHead == NULL) {
        cout << "  No history to export!\n";
        return;
    }

    ofstream file("history_export.csv");

    // Write the column header row
    file << "ID,Location,Severity,Description,Status,ReportedAt,CompletedAt,ResolutionSteps\n";

    HistoryNode* current = historyHead;

    while (current != NULL) {

        Fault& f = current->data;   // Convenient reference to the fault data

        // Make copies so we can sanitise them without altering the original
        string desc = f.description;
        string res = f.resolutionSummary;

        // Replace any commas with semicolons to preserve CSV integrity
        for (char& c : desc) if (c == ',') c = ';';
        for (char& c : res)  if (c == ',') c = ';';

        // Write one CSV row per fault
        file << f.id << ","
            << f.location << ","
            << severityToString(f.severity) << ","
            << desc << ","
            << "Resolved" << ","
            << f.timestamp << ","
            << f.completionTime << ","
            << res << "\n";

        current = current->next;
    }

    file.close();

    cout << "  CSV saved as history_export.csv\n";
}

// ════════════════════════════════════════════════════════════════
//  MENUS
// ════════════════════════════════════════════════════════════════

// Sub-menu for Task 1: submit, list, and search faults.
// Loops until the user chooses [0] to return to the main menu.
void faultReportingMenu() {
    int choice;
    do {
        cout << "\n";
        separator('=');
        cout << "            FAULT REPORTING MENU\n";
        separator('=');
        cout << "  [1]  Submit New Fault\n";
        cout << "  [2]  View All Faults\n";
        cout << "  [3]  Search by ID\n";
        separator('-');
        cout << "  [0]  Back\n";
        separator('=');
        cout << "  Choice: ";

        if (!safeReadInt(choice)) choice = -1;

        switch (choice) {
        case 1: submitFault();     break;
        case 2: viewAllFaults();   break;
        case 3: searchFaultByID(); break;
        case 0: cout << "  Returning...\n"; break;
        default: cout << "  Invalid!\n";
        }
    } while (choice != 0);
}

// Sub-menu for Task 4: check the status of one fault or all faults.
// Loops until the user chooses [0] to return to the main menu.
void statusMenu() {
    int choice;
    do {
        cout << "\n";
        separator('=');
        cout << "          FAULT STATUS TRACKING MENU\n";
        separator('=');
        cout << "  [1]  Check Status by ID\n";
        cout << "  [2]  View All Statuses\n";
        separator('-');
        cout << "  [0]  Back\n";
        separator('=');
        cout << "  Choice: ";

        if (!safeReadInt(choice)) choice = -1;

        switch (choice) {
        case 1: viewStatus();      break;
        case 2: viewAllStatuses(); break;
        case 0: cout << "  Returning...\n"; break;
        default: cout << "  Invalid!\n";
        }
    } while (choice != 0);
}

// Sub-menu for Task 5: view the history list, search it, or export to CSV.
// Loops until the user chooses [0] to return to the main menu.
void historyMenu() {
    int choice;
    do {
        cout << "\n";
        separator('=');
        cout << "              FAULT HISTORY MENU\n";
        separator('=');
        cout << "  [1]  View All Resolved Faults\n";
        cout << "  [2]  Search History by ID\n";
        cout << "  [3]  Export History to CSV\n";
        separator('-');
        cout << "  [0]  Back\n";
        separator('=');
        cout << "  Choice: ";

        if (!safeReadInt(choice)) choice = -1;

        switch (choice) {
        case 1: viewHistory();        break;
        case 2: searchHistoryByID();  break;
        case 3: exportHistoryToCSV(); break;
        case 0: cout << "  Returning...\n"; break;
        default: cout << "  Invalid!\n";
        }
    } while (choice != 0);
}

// ════════════════════════════════════════════════════════════════
//  MAIN
// ════════════════════════════════════════════════════════════════

// Entry point of the program.
// Displays the main menu in a loop and dispatches to the appropriate
// sub-menu or function until the user selects [0] to exit.
int main() {
    int choice;

    do {
        cout << "\n";
        separator('=');
        cout << "        FAULT REPAIR MANAGEMENT SYSTEM\n";
        separator('=');
        cout << "  [1]  Fault Reporting\n";
        cout << "  [2]  Fault Processing\n";
        cout << "  [3]  Repair Fault\n";
        cout << "  [4]  Fault Status Tracking\n";
        cout << "  [5]  Fault History\n";
        separator('-');
        cout << "  [0]  Exit\n";
        separator('=');
        cout << "  Choice: ";

        if (!safeReadInt(choice)) choice = -1;

        switch (choice) {
        case 1: faultReportingMenu();       break;  // Task 1: submit / view / search
        case 2: priorityFaultProcessing();  break;  // Task 2: pick fault to work on
        case 3: repairFault();              break;  // Task 3: execute repair steps
        case 4: statusMenu();               break;  // Task 4: check fault status
        case 5: historyMenu();              break;  // Task 5: view / export history
        case 0:
            separator('=');
            cout << "  Goodbye!\n";
            separator('=');
            break;
        default:
            cout << "  Invalid option!\n";
        }

    } while (choice != 0);

    return 0;
}
