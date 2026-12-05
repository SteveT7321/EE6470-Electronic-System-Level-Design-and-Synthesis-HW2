#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace std;

#include "Filter.h"
#include "Testbench.h"
#ifdef USE_BUS
#include "MemoryMap.h"
#include "SimpleBus.h"
#endif

int sc_main(int argc, char **argv) {
  if ((argc < 3) || (argc > 4)) {
    cout << "Usage : " << argv[0]
         << " in_image_file_name out_image_file_name [quantum_ns]" << endl;
    return 0;
  }
  Testbench tb("tb");
  Filter filter("filter");
#ifdef USE_BUS
  SimpleBus<1, 1> bus("bus");
  bus.set_clock_period(sc_time(CLOCK_PERIOD, SC_NS));
  tb.initiator.i_skt(bus.t_skt[0]);
  bus.setDecode(0, MM_FILTER_MM_BASE, MM_FILTER_MM_BASE + MM_FILTER_MM_SIZE - 1);
  bus.i_skt[0](filter.t_skt);
  tb.set_base_addr(MM_FILTER_MM_BASE);
#else
  tb.initiator.i_skt(filter.t_skt);
#endif
#ifdef QUANTUM_KEEPER
  double quantum_ns = (argc == 4) ? atof(argv[3]) : 100000.0;
  tb.initiator.set_quantum(sc_time(quantum_ns, SC_NS));
  cout << "Global quantum == " << quantum_ns << " ns" << endl;
#endif

  if (tb.read_bmp(argv[1]) != 0) return 1;
  auto t0 = chrono::steady_clock::now();
  sc_start();
  auto t1 = chrono::steady_clock::now();
  cout << "Simulated time == " << sc_time_stamp() << endl;
  cout << "Wall-clock time == "
       << chrono::duration<double, milli>(t1 - t0).count() << " ms" << endl;
  cout << "Filter read  transactions == " << filter.counter_read << endl;
  cout << "Filter write transactions == " << filter.counter_write << endl;
  tb.write_bmp(argv[2]);
  return 0;
}
