#include <stdlib.h>
#include <string.h>
#include "lists.h"

/**
 * add_node - Insert a node at the beginning of a singly linked list.
 * @head: Address of the list's head pointer.
 * @str: String to copy into the new node.
 *
 * Return: The new node on success, or NULL on failure.
 */
list_t *add_node(list_t **head, const char *str)
{
	list_t *new_node;
	size_t len = 0;

	if (head == NULL || str == NULL)
		return (NULL);

	new_node = malloc(sizeof(*new_node));
	if (new_node == NULL)
		return (NULL);

	new_node->str = strdup(str);
	if (new_node->str == NULL)
	{
		free(new_node);
		return (NULL);
	}

	while (str[len] != '\0')
		len++;

	new_node->len = len;
	new_node->next = *head;
	*head = new_node;

	return (new_node);
}
