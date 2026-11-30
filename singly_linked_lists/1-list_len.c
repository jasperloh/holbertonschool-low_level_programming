#include "lists.h"

/**
 * list_len - Count the nodes in a singly linked list.
 * @h: Pointer to the first node.
 *
 * Return: The number of nodes in the list.
 */
size_t list_len(const list_t *h)
{
	size_t count = 0;

	while (h != NULL)
	{
		count++;
		h = h->next;
	}

	return (count);
}
