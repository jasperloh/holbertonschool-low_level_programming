#include "lists.h"

/**
 * dlistint_len - Returns the number of nodes in a doubly linked list
 * @h: Pointer to the head of the list
 *
 * Return: Number of nodes
 */
size_t dlistint_len(const dlistint_t *h)
{
	/* Initialise counter */
	size_t count = 0;

	/* Traverse the linked list */
	while (h != NULL)
	{
		count++;
		h = h->next;
	}

	/* Return the counter */
	return (count);
}
