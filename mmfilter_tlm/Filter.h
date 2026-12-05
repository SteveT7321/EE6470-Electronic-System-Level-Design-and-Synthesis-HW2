#ifndef FILTER_H_
#define FILTER_H_
#include <systemc>
using namespace sc_core;

#include <tlm>
#include <tlm_utils/simple_target_socket.h>

#include "filter_def.h"

class Filter : public sc_module {
public:
  tlm_utils::simple_target_socket<Filter> t_skt;

  // Number of transactions that reached this target module
  unsigned long counter_read = 0;
  unsigned long counter_write = 0;

  SC_HAS_PROCESS(Filter);
  Filter(sc_module_name n);
  ~Filter() = default;

private:
  sc_fifo<unsigned int> i_pixel;  // {R, G, B, flag}
  sc_fifo<unsigned int> o_result; // {R, G, B, 0}

  void do_filter();
  void blocking_transport(tlm::tlm_generic_payload &payload,
                          sc_core::sc_time &delay);
};
#endif
