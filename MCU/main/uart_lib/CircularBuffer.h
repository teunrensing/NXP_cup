#ifndef CIRCULARBUFFER_H
#define CIRCULARBUFFER_H

#include <cstddef>  // Provides the definition for size_t

/**
 * @class CircularBuffer
 * @brief A generic circular buffer (ring buffer) implementation.
 *
 * A circular buffer is a fixed-size buffer that works in a circular manner.
 * When the buffer is full, the head wraps around to the beginning, allowing
 * new data to overwrite the oldest data when full. This implementation provides
 * methods to add, remove, and query the state of the buffer.
 *
 * @tparam T         The data type of elements stored in the buffer.
 * @tparam BufferSize The maximum number of elements the buffer can hold.
 */
template<typename T, size_t BufferSize>
class CircularBuffer {
public:
    /**
     * @brief Default constructor. Initializes an empty circular buffer.
     */
    CircularBuffer() :
        head(0), tail(0), full(false) {
    }

    /**
     * @brief Adds an element to the buffer.
     * @param item The element to add.
     * @return True if the element was successfully added, false if the buffer is full.
     *
     * This method inserts the element at the current head position and
     * advances the head to the next position. If the buffer becomes full
     * after insertion, the head will wrap around and overwrite the oldest data.
     */
    bool push(const T &item) {
        if (full) {
            return false;  // Buffer is full, cannot add the item.
        }

        buffer[head] = item;             // Insert item at head position.
        head = (head + 1) % BufferSize;  // Advance head, wrap around if necessary.

        if (head == tail) {
            full = true;  // Buffer is now full if head catches up to tail.
        }

        return true;
    }

    /**
     * @brief Removes an element from the buffer.
     * @param item Reference to store the removed element.
     * @return True if an element was successfully removed, false if the buffer is empty.
     *
     * This method retrieves the element at the current tail position and
     * advances the tail to the next position. If the buffer was full before
     * the removal, it will no longer be full.
     */
    bool pop(T *item) {
        if (isEmpty()) {
            return false;  // Buffer is empty, nothing to remove.
        }

        *item = buffer[tail];             // Retrieve item from tail position.
        tail = (tail + 1) % BufferSize;  // Advance tail, wrap around if necessary.
        full = false;                    // Buffer is no longer full after removing an item.

        return true;
    }

    /**
     * @brief Checks if the buffer is full.
     * @return True if the buffer is full, false otherwise.
     */
    bool isFull() const {
        return full;
    }

    /**
     * @brief Checks if the buffer is empty.
     * @return True if the buffer is empty, false otherwise.
     *
     * The buffer is empty if it is not full and the head and tail
     * indices are equal.
     */
    bool isEmpty() const {
        return (!full && (head == tail));
    }

    /**
     * @brief Returns the number of elements currently stored in the buffer.
     * @return The number of elements in the buffer.
     *
     * If the buffer is full, the size is equal to the buffer capacity (BufferSize).
     * Otherwise, the size is the difference between the head and tail positions,
     * taking into account wrap-around.
     */
    size_t size() const {
        if (full) {
            return BufferSize;  // When full, the buffer size is equal to its capacity.
        }

        if (head >= tail) {
            return head - tail;  // When head is ahead of tail, the size is straightforward.
        } else {
            return BufferSize - tail + head;  // When tail is ahead, consider the wrap-around.
        }
    }

    /**
     * @brief Clears the buffer, removing all elements.
     *
     * This resets the head and tail indices and marks the buffer as empty.
     * No actual data is erased from memory, but the buffer will behave
     * as if it is empty.
     */
    void clear() {
        head = tail = 0;  // Reset head and tail positions.
        full = false;     // Mark the buffer as empty.
    }

private:
    T buffer[BufferSize];  // Array to hold buffer elements.
	size_t head;           // Index of the head of the buffer
	size_t tail;           // Index of the tail of the buffer
	bool full;             // Indicator if the buffer is full
};

#endif  // CIRCULARBUFFER_H
