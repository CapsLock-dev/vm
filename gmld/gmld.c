#include "gmld_toolset.h"
#include "gmld_defs.h"

#include "format.h" 
#include "logger.h"
#include "gminit.c"
#include "gm.c"
#include "memory.c"

#include <string.h>
#include <stdio.h>

int main()
{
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


	GmFile deepparsed;
	if(!gmld_parse_full(prog2, &deepparsed)) return 1;
	GmSection st=
	{
		.stype=GMLD_SYMTAB,
		.sflags=GMLD_READ,
		.entries_count=0,
		.data.symbols=NULL,
		.sname=strmkdyn(".symtab_test")
	};
	GmSymbol sm=
	{
		.ssem=GMLD_DATA_RELOC,
		.stype=GMLD_GLOBAL,
		.offset=2,
		.size=10,
		.syminfo=0,
		.name=strmkdyn("test_symbol")
	};
	if(!gmld_mark_symbol(&st, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };
	if(!gmld_add_section(&deepparsed, &st)) { LOG_BUG("didn't add section"); return 1; };
	st.data.symbols=NULL;
	st.entries_count=0;

	st.sname=strmkdyn(".symtab_2_sec");
	if(!gmld_add_section(&deepparsed, &st)) { LOG_BUG("didn't add section"); return 1; };
	
	st.sname=strmkdyn(".text_2");
	st.stype=GMLD_TEXT;
	st.data.raw=prog2;
	st.length=newlen;
	if(!gmld_add_section(&deepparsed, &st)) { LOG_BUG("didn't add section"); return 1; };
	
	st.sname=strmkdyn(".symtab3");
	st.stype=GMLD_SYMTAB;
	st.data.symbols=NULL;
	st.entries_count=0;
	st.length=0;
	if(!gmld_add_section(&deepparsed, &st)) { LOG_BUG("didn't add section"); return 1; };

	st.sname=strmkdyn(".reloctab_test");
	st.stype=GMLD_RELOCTAB;
	st.data.relocations=NULL;
	st.entries_count=0;
	st.length=0;
	if(!gmld_add_section(&deepparsed, &st)) { LOG_BUG("didn't add section"); return 1; };
	
	sm.name=strmkdyn("a_symbol_1");
	if(!gmld_mark_symbol(deepparsed.sections+2, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };
	sm.name=strmkdyn("a_symbol_2");
	if(!gmld_mark_symbol(deepparsed.sections+2, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };

	sm.name=strmkdyn("b_symbol_2");
	if(!gmld_mark_symbol(deepparsed.sections+4, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };
	sm.name=strmkdyn("b_symbol_1");
	if(!gmld_mark_symbol(deepparsed.sections+4, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };
	sm.name=strmkdyn("b_symbol_3");
	if(!gmld_mark_symbol(deepparsed.sections+4, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };
	sm.name=strmkdyn("b_symbol_4");
	if(!gmld_mark_symbol(deepparsed.sections+4, &(deepparsed.sections[0]), &sm)) { LOG_BUG("didn't mark symbol"); return 1; };

	GmRelocation rl=
	{
		.reqs=GMLD_FUNCTION,
		.offset=231,
		.requested_symbol=strmkdyn("a_relocation_1"),
		.target=NULL
	};
	if(!gmld_mark_relocation(deepparsed.sections+5, deepparsed.sections+2, &rl)) return 4;
	rl.requested_symbol=strmkdyn("a_relocation_2");
	if(!gmld_mark_relocation(deepparsed.sections+5, deepparsed.sections+2, &rl)) return 4;
	rl.requested_symbol=strmkdyn("a_relocation_3");
	if(!gmld_mark_relocation(deepparsed.sections+5, deepparsed.sections+2, &rl)) return 4;


	if(!gmld_strip_section(&deepparsed, 3)) return 2;
	if(!gmld_unmark_symbol(deepparsed.sections+3, 2)) return 3;
	if(!gmld_unmark_relocation(deepparsed.sections+4, 1)) return 3;

	if(!gmld_strip_section_by_name(&deepparsed, ".symtab3")) return 2;

	//free(prog); free(prog2); gmld_dealloc_gmfile(&deepparsed); return 0;
	parsed=deepparsed.sections;
	if(!parsed) { LOG_BUG("parsing prog3 returned error"); free(prog2); free(prog); return 0;}
	sc=deepparsed.seccount;
	LOG_INFO("%zu sections found:", sc);
	for(size_t i=0; i<sc; i++)
	{
		LOG_INFO("section #%zu \"%s\"", parsed[i].infile_index, parsed[i].sname);
		switch(parsed[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				for(size_t i1=0; i1<parsed[i].entries_count; i1++)
					LOG_INFO("symbol \"%s\" for section \"%s\"", parsed[i].data.symbols[i1].name, parsed[i].data.symbols[i1].target->sname);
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
	fprintf(stderr, "\n%s\n", (gmld_check_format(prog2, newlen) ? "true" : "false")); //
	for(size_t i=0; i<newlen; i++)
		putc((char)prog2[i], stdout);
	gmld_dealloc_gmfile(&deepparsed);
	free(prog); free(prog2);
}
