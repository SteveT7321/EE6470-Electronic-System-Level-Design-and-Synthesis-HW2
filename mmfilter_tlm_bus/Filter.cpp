#include <iomanip>

#include "Filter.h"

Filter::Filter(sc_module_name n)
    : sc_module(n), t_skt("t_skt"), i_pixel("i_pixel", WIN * WIN),
      o_result("o_result", 4) {
  SC_THREAD(do_filter);
  t_skt.register_b_transport(this, &Filter::blocking_transport);
}

void Filter::do_filter() {
  // Data buffers, kept between two output pixels of the same row:
  //   win : the 5x5 pixel window (4 of its 5 columns are reused)
  //   med : the 3x3 medians      (2 of its 3 columns are reused)
  unsigned char win[3][WIN][WIN] = {};       // [channel][row][column]
  unsigned char med[3][MASK_Y][MASK_X] = {}; // [channel][row][column]
  word w;

  auto store = [&](int v, int u) {
    win[0][v][u] = w.uc[0];
    win[1][v][u] = w.uc[1];
    win[2][v][u] = w.uc[2];
  };

  while (true) {
    w.uint = i_pixel.read();
    if (w.uc[3]) {
      // New window: 25 pixels, all 9 medians are computed
      for (int v = 0; v < WIN; ++v)
        for (int u = 0; u < WIN; ++u) {
          if (v || u) w.uint = i_pixel.read();
          store(v, u);
        }
      for (int c = 0; c < 3; ++c)
        for (int v = 0; v < MASK_Y; ++v)
          for (int u = 0; u < MASK_X; ++u)
            med[c][v][u] = median3x3(win[c], v, u);
    } else {
      // Window shifted right: reuse buffers, read the new column (5 pixels)
      for (int c = 0; c < 3; ++c) {
        for (int v = 0; v < WIN; ++v)
          for (int u = 0; u < WIN - 1; ++u)
            win[c][v][u] = win[c][v][u + 1];
        for (int v = 0; v < MASK_Y; ++v)
          for (int u = 0; u < MASK_X - 1; ++u)
            med[c][v][u] = med[c][v][u + 1];
      }
      for (int v = 0; v < WIN; ++v) {
        if (v) w.uint = i_pixel.read();
        store(v, WIN - 1);
      }
      for (int c = 0; c < 3; ++c)
        for (int v = 0; v < MASK_Y; ++v)
          med[c][v][MASK_X - 1] = median3x3(win[c], v, MASK_X - 1);
    }

    // Mean of the 9 medians
    word result;
    result.uc[0] = mean3x3(med[0]);
    result.uc[1] = mean3x3(med[1]);
    result.uc[2] = mean3x3(med[2]);
    result.uc[3] = 0;
    wait(FILTER_LATENCY * CLOCK_PERIOD, SC_NS); // emulate computation time
    o_result.write(result.uint);
  }
}

void Filter::blocking_transport(tlm::tlm_generic_payload &payload,
                                sc_core::sc_time &delay) {
  sc_dt::uint64 addr = payload.get_address();
  unsigned char *data_ptr = payload.get_data_ptr();
  word w;

  switch (payload.get_command()) {
  case tlm::TLM_READ_COMMAND:
    counter_read++;
    switch (addr) {
    case MM_FILTER_RESULT_ADDR:
      w.uint = o_result.read();
      break;
    case MM_FILTER_CHECK_ADDR:
      w.uint = o_result.num_available();
      break;
    default:
      std::cerr << "Error! Filter::blocking_transport: read address 0x"
                << std::setfill('0') << std::setw(8) << std::hex << addr
                << std::dec << " is not valid" << std::endl;
      payload.set_response_status(tlm::TLM_ADDRESS_ERROR_RESPONSE);
      return;
    }
    for (int i = 0; i < 4; ++i) data_ptr[i] = w.uc[i];
    break;

  case tlm::TLM_WRITE_COMMAND:
    counter_write++;
    switch (addr) {
    case MM_FILTER_R_ADDR:
      for (int i = 0; i < 4; ++i) w.uc[i] = data_ptr[i];
      i_pixel.write(w.uint);
      break;
    default:
      std::cerr << "Error! Filter::blocking_transport: write address 0x"
                << std::setfill('0') << std::setw(8) << std::hex << addr
                << std::dec << " is not valid" << std::endl;
      payload.set_response_status(tlm::TLM_ADDRESS_ERROR_RESPONSE);
      return;
    }
    break;

  default:
    payload.set_response_status(tlm::TLM_GENERIC_ERROR_RESPONSE);
    return;
  }
  delay += sc_time(CLOCK_PERIOD, SC_NS); // one register access = one cycle
  payload.set_response_status(tlm::TLM_OK_RESPONSE);
}
