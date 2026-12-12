#include "common/Constants.h"
#include <iostream>
#include <set>
using namespace nexora;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed line " << __LINE__ << '\n'; return 1; } } while(false)
int main() {
    CHECK(trim("　 عربى 🐱 \r\n") == "عربى 🐱");
    CHECK(validateUsername("Hello مرحبا ✨"));
    CHECK(!validateMessage("\t \n　"));
    CHECK(!validateUsername(" \xc2\xa0 "));
    CHECK(!validateMessage(std::string("A\0B",3)));
    CHECK(!validateUsername("Bad\nname"));
    CHECK(validateUsername(std::string(45,'x')+"🙂"));
    CHECK(!validateUsername(std::string(46,'x')+"🙂"));
    CHECK(validateMessage(std::string(251,'x')+"🙂"));
    CHECK(!validateMessage(std::string(252,'x')+"🙂"));
    for (auto s : {"\xc0\xaf","\xf0\x8f\xbf\xbf","\xed\xa0\x80","\xf4\x90\x80\x80","\x80","\xff","\xd2"})
        CHECK(!validUtf8(s) && !validateUsername(s) && !validateMessage(s));
    for (auto ip : {"","10.1.1","10.0.1.256","-1.2.3.4","1.1.1.1.","127.0.0.01","1..1.1"}) CHECK(!validateIPv4(ip));
    CHECK(validateIPv4("127.0.0.1") && validateIPv4("10.255.0.4"));
    CHECK(!validatePort(0) && validatePort(1) && validatePort(65535) && !validatePort(65536));
    CHECK(!validateRoomId("a/b") && !validateRoomId("") && !validateRoomId(std::string(33,'x')));
    std::set<std::string> ids;
    for (int i=0;i<100;++i) {
        auto id=generateRoomId();
        CHECK(id.size()==12 && validateRoomId(id) && ids.insert(id).second);
    }
}
