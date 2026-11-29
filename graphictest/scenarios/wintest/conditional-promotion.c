/* CMOC 0.1.101 reproducer; compile to assembly, do not link as a test app. */
extern void consume(int value);
void sample(int alternate) { consume(alternate ? 80 : 128); }
