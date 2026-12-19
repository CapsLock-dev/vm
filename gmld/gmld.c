#include "gmld_toolset.h"
#include "gmld_defs.h"

#include "format.h" 
#include "logger.h"
#include "gminit.c"
#include "gm.c"
#include "memory.c"

#include <string.h>
#include <stdio.h>

static void print_gmf(GmFile*file)
{
	GmSection*parsed=file->sections;
	size_t sc=file->seccount;
	LOG_INFO("%zu sections found:", sc);
	for(size_t i=0; i<sc; i++)
	{
		LOG_INFO("section #%zu \"%s\"", parsed[i].infile_index, parsed[i].sname);
		switch(parsed[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				for(size_t i1=0; i1<parsed[i].entries_count; i1++)
					LOG_INFO("symbol \"%s\" for section #%zu \"%s\"", parsed[i].data.symbols[i1].name, parsed[i].data.symbols[i1].target->infile_index, parsed[i].data.symbols[i1].target->sname);
					//LOG_INFO("symbol \"%s\" for section \"%s\"", parsed[i].data.symbols[i1].name, "asdd");
				break;
			}
			case(GMLD_RELOCTAB):
			{
				for(size_t i1=0; i1<parsed[i].entries_count; i1++)
					LOG_INFO("relocation for \"%s\" in section \"%s\"", parsed[i].data.relocations[i1].requested_symbol, parsed[i].data.relocations[i1].target->sname);
				break;
			}
			default:
			{
				uint8_t*printhead=parsed[i].data.raw;
				for(size_t i1=0; i1<parsed[i].length; i1+=4)
				{
					LOG_INFO("%2x %2x %2x %2x",
							*printhead,
							(i1+1<parsed[i].length ? printhead[1] : 0),
							(i1+2<parsed[i].length ? printhead[2] : 0),
							(i1+3<parsed[i].length ? printhead[3] : 0)
						   );
					printhead+=4;
				}
			}
		}
		LOG_INFO("\n");
	}
}


int main()
{
	LOGGER_STATE_MODIFY(0);
	LOGGER_STATE_MODIFY(
					LOGGER_ENABLE_INFO|
					LOGGER_ENABLE_WARNINGS|
					LOGGER_ENABLE_DEBUG|
					LOGGER_ENABLE_BUG|
					LOGGER_ENABLE_ERRORS|
					0
					);
	char filename[128];
	fgets(filename, 128, stdin);
	filename[strlen(filename)-1]='\0';
	Vm vv;
	vm_init(&vv, 1024<<5, 1024);
	uint8_t*prog=load_program_from_file(&vv, filename);
	if(!prog) printf("unsuccessful code loading\n");
	size_t newlen;
	uint8_t*prog2=gmld_update_abi(prog, &newlen);
	
	size_t sc=1;
	GmSection*parsed;//=gmld_parse_sections(prog2, &sc);
	//if(!parsed) { LOG_BUG("parsing prog2 returned error"); free(prog2); free(prog); return 0;}


	GmFile deepparsed, dp2;
	dp2.seccount=0;
	dp2.sections=NULL;
	if(!gmld_parse_full(prog2, &deepparsed)) return 1;
	if(!gmld_strip_section(&deepparsed, 0)) return 3;
	free(prog);
	prog=malloc(256);
	for(size_t i=0; i<256; i++)
		prog[i]=i;
	GmSymbol sym;
	GmRelocation rel;
	GmSection sec;
	sec=(GmSection)
	{
		.stype=GMLD_NOTE,
		.sflags=GMLD_READ,
		.length=8,
		.data.raw=prog+232,
		.sname=strmkdyn(".filler_section")
	};
	if(!gmld_add_section(&deepparsed, &sec)) return 2;
	sec.sname=strmkdyn(".filler_section");
	if(!gmld_add_section(&dp2, &sec)) return 2;
	sec=(GmSection)
	{
		.stype=GMLD_TEXT,
		.sflags=GMLD_READ|GMLD_ENTRY|GMLD_EXECUTE,
		.length=96,
		.data.raw=prog,
		.sname=strmkdyn(".text_1")
	};
	if(!gmld_add_section(&deepparsed, &sec)) return 2;
	sec=(GmSection)
	{
		.stype=GMLD_TEXT,
		.sflags=GMLD_READ|GMLD_ENTRY|GMLD_EXECUTE,
		.length=96,
		.data.raw=prog+96,
		.sname=strmkdyn(".text_2")
	};
	if(!gmld_add_section(&dp2, &sec)) return 2;
	sec=(GmSection)
	{
		.stype=GMLD_TEXT,
		.sflags=GMLD_READ|GMLD_EXECUTE,
		.length=20,
		.data.raw=prog+192,
		.sname=strmkdyn(".text_3")
	};
	if(!gmld_add_section(&deepparsed, &sec)) return 2;
	sec=(GmSection)
	{
		.stype=GMLD_TEXT,
		.sflags=GMLD_READ|GMLD_EXECUTE,
		.length=20,
		.data.raw=prog+212,
		.sname=strmkdyn(".text_4")
	};
	if(!gmld_add_section(&dp2, &sec)) return 2;

	sec=(GmSection)
	{
		.stype=GMLD_SYMTAB,
		.sflags=GMLD_READ,
		.length=0,
		.entries_count=0,
		.data.symbols=NULL,
		.sname=strmkdyn(".symtab_1")
	};
	if(!gmld_add_section(&deepparsed, &sec)) return 2;
	sec=(GmSection)
	{
		.stype=GMLD_SYMTAB,
		.sflags=GMLD_READ,
		.length=0,
		.entries_count=0,
		.data.symbols=NULL,
		.sname=strmkdyn(".symtab_2")
	};
	if(!gmld_add_section(&dp2, &sec)) return 2;

	sym=(GmSymbol)
	{
		.ssem=GMLD_FUNCTION,
		.stype=GMLD_GLOBAL,
		.offset=16,
		.size=4,
		.syminfo=-11233323,
		.name=strmkdyn("some_function_1")
	};
	if(!gmld_mark_symbol(gmld_find_section(&deepparsed, ".symtab_1"), gmld_find_section(&deepparsed, ".text_3"), &sym)) return 5;
	sym=(GmSymbol)
	{
		.ssem=GMLD_FUNCTION,
		.stype=GMLD_GLOBAL,
		.offset=16,
		.size=4,
		.syminfo=234789124,
		.name=strmkdyn("some_function_2")
	};
	if(!gmld_mark_symbol(gmld_find_section(&dp2, ".symtab_2"), gmld_find_section(&dp2, ".text_4"), &sym)) return 5;
	sym=(GmSymbol)
	{
		.ssem=GMLD_FUNCTION,
		.stype=GMLD_GLOBAL,
		.offset=2,
		.size=8,
		.syminfo=291874192384,
		.name=strmkdyn("new_function_1")
	};
	if(!gmld_mark_symbol(gmld_find_section(&deepparsed, ".symtab_1"), gmld_find_section(&deepparsed, ".text_3"), &sym)) return 5;
	sym=(GmSymbol)
	{
		.ssem=GMLD_FUNCTION,
		.stype=GMLD_GLOBAL,
		.offset=2,
		.size=8,
		.syminfo=-7874234,
		.name=strmkdyn("new_function_2")
	};
	if(!gmld_mark_symbol(gmld_find_section(&dp2, ".symtab_2"), gmld_find_section(&dp2, ".text_4"), &sym)) return 5;

	sec=(GmSection)
	{
		.stype=GMLD_RELOCTAB,
		.sflags=GMLD_READ,
		.length=0,
		.entries_count=0,
		.data.relocations=NULL,
		.sname=strmkdyn(".reloctab_1")
	};
	if(!gmld_add_section(&deepparsed, &sec)) return 2;
	sec=(GmSection)
	{
		.stype=GMLD_RELOCTAB,
		.sflags=GMLD_READ,
		.length=0,
		.entries_count=0,
		.data.relocations=NULL,
		.sname=strmkdyn(".reloctab_2")
	};
	if(!gmld_add_section(&dp2, &sec)) return 2;

	rel=(GmRelocation)
	{
		.reqs=GMLD_FUNCTION,
		.offset=4,
		.requested_symbol=strmkdyn("some_function_1")
	};
	if(!gmld_mark_relocation(gmld_find_section(&deepparsed, ".reloctab_1"), gmld_find_section(&deepparsed, ".text_1"), &rel)) return 6;
	rel=(GmRelocation)
	{
		.reqs=GMLD_FUNCTION,
		.offset=4,
		.requested_symbol=strmkdyn("some_function_2") //local to file
	};
	if(!gmld_mark_relocation(gmld_find_section(&dp2, ".reloctab_2"), gmld_find_section(&dp2, ".text_2"), &rel)) return 6;
	rel=(GmRelocation)
	{
		.reqs=GMLD_FUNCTION,
		.offset=12,
		.requested_symbol=strmkdyn("new_function_2") //cross ref
	};
	if(!gmld_mark_relocation(gmld_find_section(&deepparsed, ".reloctab_1"), gmld_find_section(&deepparsed, ".text_1"), &rel)) return 6;
	rel=(GmRelocation)
	{
		.reqs=GMLD_FUNCTION,
		.offset=12,
		.requested_symbol=strmkdyn("new_function_1") //not local to file
	};
	if(!gmld_mark_relocation(gmld_find_section(&dp2, ".reloctab_2"), gmld_find_section(&dp2, ".text_2"), &rel)) return 6;

	LOG_INFO("PRE SELF LINK");
	LOG_INFO("1:");
	print_gmf(&deepparsed);
	LOG_INFO("2:");
	print_gmf(&dp2);

	if(!gmld_resolve_from_self(&deepparsed)) return 11;
	if(!gmld_resolve_from_self(&dp2)) return 11;

	LOG_INFO("POST SELF LINK");
	LOG_INFO("1:");
	print_gmf(&deepparsed);
	LOG_INFO("2:");
	print_gmf(&dp2);

	GmFile parsed2;
	if(!gmld_resolve_merge(&deepparsed, &dp2, &parsed2)) return 12;

	LOG_INFO("\n---------------------------\n");

	print_gmf(&parsed2);
	
	free(prog2);
	prog2=gmld_collect_file(&deepparsed, &newlen);
	LOG_INFO("check : %s", (gmld_check_format(prog2, newlen) ? "true" : "false"));
//	for(size_t i=0; i<newlen; i++)
//		putc((char)prog2[i], stdout);
	gmld_dealloc_gmfile(&dp2);
	gmld_dealloc_gmfile(&deepparsed);
	gmld_dealloc_gmfile(&parsed2);
	free(prog); free(prog2);
}
