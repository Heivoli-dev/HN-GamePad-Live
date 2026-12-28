#include "../aroma/src/hn_protocol.hpp"
#include <cassert>
#include <iostream>
int main() {
  HNInput::State s;
  s.valid=true;s.buttons=(1u<<0)|(1u<<15);s.axes={1,-1,.25f,-.5f};
  auto packet=HNInput::encode(s);
  auto hash=packet.find('#');
  assert(hash!=std::string::npos);
  assert(std::stoul(packet.substr(0,hash))==packet.size()-hash-1);
  assert(HNInput::requestSize("1#")==0);
  assert(HNInput::requestSize("1#0")==3);
  assert(HNInput::requestSize("1#01#0")==3);
  assert(HNInput::requestSize("bogus")==-1);
  assert(HNInput::requestSize("9999#")==-1);
  std::cout<<packet;
}
