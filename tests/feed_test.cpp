#include "feed.hpp"
int main(){
 auto p=std::filesystem::temp_directory_path()/"ftv-feed-test.txt";
 {std::ofstream f(p);f<<"1\na\n0\n2\nHello Vice City\nNext line\n#ff0000\n";}
 auto f=vice::read_feed(p); if(!f||f->text!="Hello Vice City"||f->sung!=2||vice::rgb(f->color)[0]!=1)return 1;
 std::filesystem::last_write_time(p,std::filesystem::file_time_type::clock::now()-std::chrono::seconds(5));if(vice::read_feed(p))return 2;
 {std::ofstream o(p);o<<"off\n";}if(vice::read_feed(p))return 3;
 std::filesystem::remove(p);return 0;
}
