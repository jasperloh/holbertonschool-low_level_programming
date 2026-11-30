#include <stdlib.h>
#include "lists.h"

/**
 * free_list - Free every node and its string in a singly linked list.
 * @head: Pointer to the first node.
 */
void free_list(list_t *head)
{
	list_t *next;

	while (head != NULL)
	{
		next = head->next;
		free(head->str);
		free(head);
		head = next;
	}
}
