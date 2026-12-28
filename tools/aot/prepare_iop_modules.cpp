// Offline relocation and AOT input preparation only. Does not instantiate an
// IOP CPU, run module initializers or execute any original instruction.
#include "emulator/services/iop_module_loader.h"
#include "emulator/core/iop_memory.h"
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
namespace fs=std::filesystem;
using namespace ps2x::iop::detail;
struct Module {const char* name;std::uint32_t expectedBase;};
int main(int argc,char** argv) {
 try {
    if(argc!=3)throw std::runtime_error("Usage: prepare_iop_modules <original IOP directory> <output directory>");
    const fs::path source(argv[1]),out(argv[2]);fs::create_directories(out);
    const std::array modules={Module{"SIO2MAN.IRX",0x10000},Module{"PADMAN.IRX",0x11000},
        Module{"LIBSD.IRX",0x1aa00},Module{"SDRDRV.IRX",0x20400},Module{"MCMAN.IRX",0x21f00},
        Module{"MCSERV.IRX",0x49200},Module{"EZPCM.IRX",0x4ca00}};
    IopMemory memory;
    std::uint32_t cursor=0x10000;
    std::ofstream registry(out/"modules.txt"),report(out/"relocation-report.tsv");
    report<<"module\tbase\tentry\ttextBytes\timageBytes\trelocationsComplete\thash\n";
    for(const auto& m:modules) {
        std::ifstream input(source/m.name,std::ios::binary);
        if(!input)throw std::runtime_error("Original IRX is absent");
        const std::vector<std::uint8_t> image{std::istreambuf_iterator<char>(input),{}};
        auto loaded=IopModuleLoader::load(image,memory,cursor);
        if(!loaded || !loaded.relocationsComplete)throw std::runtime_error("IRX relocation failed or incomplete");
        if(loaded.base!=m.expectedBase)throw std::runtime_error("IRX base differs from original boot evidence");
        if(loaded.textSize==0 || loaded.textSize>loaded.size || (loaded.textSize&3))
            throw std::runtime_error("Invalid or missing module code range");
        cursor=loaded.nextModuleCursor;
        std::vector<std::uint8_t> text(loaded.textSize);
        if(!memory.readRam(loaded.base,text.data(),text.size()))throw std::runtime_error("Cannot read relocated text");
        std::uint64_t hash=1469598103934665603ull;
        for(auto byte:text)hash=(hash^byte)*1099511628211ull;
        std::string name=m.name;
        for(char& c:name)c=std::isalnum(static_cast<unsigned char>(c))?
            static_cast<char>(std::tolower(static_cast<unsigned char>(c))):'_';
        std::ofstream file(out/(name+".bin"),std::ios::binary);
        file.write(reinterpret_cast<const char*>(text.data()),static_cast<std::streamsize>(text.size()));
        if(!file)throw std::runtime_error("Cannot write relocated AOT input");
        registry<<name<<' '<<std::hex<<loaded.base<<' '<<loaded.textSize<<' '<<hash<<'\n';
        report<<name<<"\t0x"<<std::hex<<loaded.base<<"\t0x"<<loaded.entry<<'\t'<<std::dec
              <<loaded.textSize<<'\t'<<loaded.size<<"\ttrue\t"<<std::hex<<hash<<'\n';
        std::cout<<name<<": base=0x"<<std::hex<<loaded.base<<" entry=0x"<<loaded.entry
                 <<" text="<<std::dec<<loaded.textSize<<" relocations complete; no code executed\n";
    }
    if(!registry || !report)throw std::runtime_error("Cannot write module manifests");
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
