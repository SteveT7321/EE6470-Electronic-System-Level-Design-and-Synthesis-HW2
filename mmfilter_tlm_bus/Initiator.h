#ifndef INITIATOR_H_
#define INITIATOR_H_
#include <systemc>
using namespace sc_core;

#include <tlm>
#include <tlm_utils/simple_initiator_socket.h>
#include <tlm_utils/tlm_quantumkeeper.h>

// Without QUANTUM_KEEPER every transaction and every delay is synchronised
// with wait() immediately.  With QUANTUM_KEEPER (loosely-timed, temporal
// decoupling) the delays are accumulated in a local time offset and the
// initiator only synchronises once the global quantum is used up, or when it
// explicitly has to wait for another process (sync()).
class Initiator : public sc_module {
public:
  tlm_utils::simple_initiator_socket<Initiator> i_skt;

  SC_HAS_PROCESS(Initiator);
  Initiator(sc_module_name n);

  void set_quantum(sc_time quantum);

  int read_from_socket(sc_dt::uint64 addr, unsigned char rdata[], int dataLen);
  int write_to_socket(sc_dt::uint64 addr, unsigned char wdata[], int dataLen);

  void consume(sc_time t); // let time pass for this initiator
  void sync();             // catch up with the global simulation time

private:
  void do_trans(tlm::tlm_generic_payload &trans);
  tlm::tlm_generic_payload trans;
  unsigned char byte_enable[4] = {0xff, 0xff, 0xff, 0xff};
  tlm_utils::tlm_quantumkeeper m_qk;
};
#endif
