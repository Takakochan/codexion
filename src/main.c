#include "codexion.h"
#include <pthread.h>
#include <stdio.h>

int	main(int argc, char **argv)
{
	t_parameter	params;
	t_session	*session;

	params = parser_init_param(argc, argv);
	session = init_session(params);
	/* TODO: remove this once coder.c / dongle.c consume params */
	// fprintf(stderr,
	// 	"coders=%d burnout=%d compile=%d debug=%d refactor=%d "
	// 	"compiles_required=%d cooldown=%d scheduler=%s\n",
	// 	params.number_of_coders, params.time_to_burnout,
	// 	params.time_to_compile, params.time_to_debug,
	// 	params.time_to_refactor, params.number_of_compiles_required,
	// 	params.dongle_cooldown, params.scheduler);
	// return (0);
}
