#pragma once
struct mg_mgr;
// Call only in the Mongoose event-loop task, after initialization.
void loxoneModbusPoll(struct mg_mgr& manager);
