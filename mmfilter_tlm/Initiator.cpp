#include "Initiator.h"

Initiator::Initiator(sc_module_name n) : sc_module(n), i_skt("i_skt") {
  set_quantum(sc_time(100, SC_US));
}

void Initiator::set_quantum(sc_time quantum) {
  m_qk.set_global_quantum(quantum);
  m_qk.reset();
}

int Initiator::read_from_socket(sc_dt::uint64 addr, unsigned char rdata[],
                                int dataLen) {
  trans.set_read();
  trans.set_address(addr);
  trans.set_byte_enable_length((const unsigned int)dataLen);
  trans.set_byte_enable_ptr(byte_enable);
  trans.set_data_length((const unsigned int)dataLen);
  trans.set_data_ptr(rdata);
  do_trans(trans);
  return trans.is_response_ok() ? 0 : -1;
}

int Initiator::write_to_socket(sc_dt::uint64 addr, unsigned char wdata[],
                               int dataLen) {
  trans.set_write();
  trans.set_address(addr);
  trans.set_byte_enable_length((const unsigned int)dataLen);
  trans.set_byte_enable_ptr(byte_enable);
  trans.set_data_length((const unsigned int)dataLen);
  trans.set_data_ptr(wdata);
  do_trans(trans);
  return trans.is_response_ok() ? 0 : -1;
}

void Initiator::do_trans(tlm::tlm_generic_payload &trans) {
  trans.set_response_status(tlm::TLM_INCOMPLETE_RESPONSE);
#ifdef QUANTUM_KEEPER
  sc_time delay = m_qk.get_local_time();
  i_skt->b_transport(trans, delay);
  m_qk.set(delay);
  if (m_qk.need_sync()) m_qk.sync();
#else
  sc_time delay = SC_ZERO_TIME;
  i_skt->b_transport(trans, delay);
  wait(delay);
#endif
  if (trans.is_response_error()) {
    SC_REPORT_ERROR("Initiator", trans.get_response_string().c_str());
  }
}

void Initiator::consume(sc_time t) {
#ifdef QUANTUM_KEEPER
  m_qk.inc(t);
  if (m_qk.need_sync()) m_qk.sync();
#else
  wait(t);
#endif
}

void Initiator::sync() {
#ifdef QUANTUM_KEEPER
  m_qk.sync();
#endif
}
