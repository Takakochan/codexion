
#include "codexion.h"

static void	coder_hand(t_coder *coder)
{
	if (coder->left_hand->dongle_id < coder->right_hand->dongle_id)
	{
		dongle_take(coder->left_hand, coder);
		print_log(coder, " has taken a dongle\n");
		dongle_take(coder->right_hand, coder);
		print_log(coder, " has taken a dongle\n");
	}
	else
	{
		dongle_take(coder->right_hand, coder);
		print_log(coder, " has taken a dongle\n");
		dongle_take(coder->left_hand, coder);
		print_log(coder, " has taken a dongle\n");
	}
}

static void	coder_compiling(t_coder *coder)
{
	print_log(coder, " is compiling\n");
	usleep(coder->session->parameter.time_to_compile * 1000);
	coder->last_compiled = codexion_clock();
}

static void	coder_dongle_release(t_coder *coder)
{
	dongle_release(coder->left_hand, coder);
	dongle_release(coder->right_hand, coder);
}

static void	coder_debugging(t_coder *coder)
{
	print_log(coder, " is debugging\n");
	usleep(coder->session->parameter.time_to_debug);
}

static void	coder_refactoring(t_coder *coder)
{
	print_log(coder, " is refactoring\n");
	usleep(coder->session->parameter.time_to_refactor);
}

void	*coder_workflow(void *arg)
{
	t_coder *coder = arg;
	while ((int)coder->compile_count < coder->session->parameter.number_of_compiles_required)
	{
		coder_hand(coder);
		coder_compiling(coder);
		coder_dongle_release(coder);
		coder_debugging(coder);
		coder_refactoring(coder);
		is_he_burnedout(coder);
	}
	return (NULL);
}
