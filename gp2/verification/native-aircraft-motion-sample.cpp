// Reuse the canonical motion parser and member-by-member comparisons, while
// accepting a focused capture rather than requiring every suite category.
#define main steering_suite_main
#include "../native/mission/tests/steering_test.cpp"
#undef main
int main(int argc,char**argv)try {
 if(argc!=2)return 2;
 const auto tables=load_steering_tables(argv[1]);std::string line;unsigned count=0;
 while(std::getline(std::cin,line)) {
  Row row(line);if(row.read<std::string>()!="motion")throw std::runtime_error("Expected motion sample");
  row.read();motion_case(row,tables);std::string extra;
  if(row.data>>extra)throw std::runtime_error("Unused motion values");++count;
 }
 if(!count)throw std::runtime_error("Empty motion sample");
 std::cout<<"PASS "<<count<<" actual original aircraft motion callbacks\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
