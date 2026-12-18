#pragma once
// Skip a bounded, varying number of hook entries after a rejected context.
// No native is ever called on a skipped or rejected entry.
struct ContextRetry {
 unsigned remaining=0, phase=0, skipped=0, attempts=0;
 bool allow(){if(remaining){--remaining;++skipped;return false;}++attempts;return true;}
 bool force58(){++attempts;return true;}
 void result(bool accepted){if(accepted){remaining=0;phase=0;return;} remaining=3+(phase++%5);}
};
